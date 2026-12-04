// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/AutomationTest.h"
#include "Misc/NotNull.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyLayerStackRenderContext.h"
#include "OdysseyRenderContext.h"
#include "OdysseyTextureLayerFolder.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTextureTestUtils.h"

namespace Odyssey::RenderContextTests
{
namespace TextureTests = Odyssey::TextureTests;
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
constexpr float Tolerance = 0.001f;

/** A render function filling the destination area with a color. */
IOdysseyTextureRenderingAbility::FRenderFunction Solid(FLinearColor Color)
{
    return [Color](FRDGBuilder& Graph, ERHIFeatureLevel::Type, FRDGTextureRef Target,
        const FIntRect&, const FIntRect& Destination, const FMatrix&) -> void
    {
        AddClearRenderTargetPass(Graph, Target, Color, Destination);
    };
}

/** Renders a node through Render_GameThread() with an optional context, and reads the whole canvas back. */
TArray<FLinearColor> ReadAs(IOdysseyTextureRenderingAbility* Renderer, uint64 Type, const FOdysseyRenderContext* Context)
{
    TStrongObjectPtr<UTextureRenderTarget2D> Target = TextureTests::MakeFloatRenderTarget(FIntPoint(TextureTests::PatternWidth, TextureTests::PatternHeight));
    Renderer->Render_GameThread(Target.Get(), Type, Context);
    return TextureTests::ReadRenderTarget(Target.Get());
}

/** ReadAs() for a final render (EOdysseyRenderingType::Render), as for exports. */
TArray<FLinearColor> Read(IOdysseyTextureRenderingAbility* Renderer, const FOdysseyRenderContext* Context)
{
    return ReadAs(Renderer, EOdysseyRenderingType::Render, Context);
}

/** A texture holding the raster pattern in its single raster layer. */
struct FStackFixture
{
    /** The texture owning the layer stack, kept alive by the fixture. */
    TStrongObjectPtr<UTexture2D> Texture;
    /** The raster layer holding the pattern. */
    UOdysseyTextureLayerImageRaster* Layer = nullptr;
    /** The layer stack of the texture. */
    UOdysseyLayerStack* Stack = nullptr;
};

/** Creates a transient pattern texture with a layer stack holding the pattern in its single raster layer. */
FStackFixture MakeStack()
{
    FStackFixture Fixture;
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const PatternTexture = TextureTests::MakePatternTexture(TransientPackage, TSF_BGRA8);
    Fixture.Texture.Reset(PatternTexture);
    Fixture.Layer = TextureTests::MakePatternLayer(Fixture.Texture.Get());
    Fixture.Stack = Fixture.Layer->GetLayerStack();
    return Fixture;
}

/** Adds the layer stack extension to a context, rendering every layer at its own opacity whatever the display options of the stack. */
FOdysseyLayerStackRenderContext& AddLayerContext(FOdysseyRenderContext& Context)
{
    FOdysseyLayerStackRenderContext& LayerContext = Context.FindOrAddExtension<FOdysseyLayerStackRenderContext>();
    LayerContext.bUseDisplayOnlyCurrentLayer = false;
    return LayerContext;
}

/** A folder above the raster layer of the fixture, holding a raster layer. */
struct FFolderFixture
{
    /** The folder added above the raster layer of the fixture. */
    UOdysseyLayer* Folder = nullptr;
    /** The raster layer added in the folder. */
    UOdysseyLayer* Child = nullptr;
};

/** Adds a folder above the current layer of a stack, and a raster layer in that folder. */
FFolderFixture AddFolder(TNotNull<UOdysseyLayerStack*> Stack)
{
    FFolderFixture Fixture;
    UClass* const FolderClass = UOdysseyTextureLayerFolder::StaticClass();
    Fixture.Folder = Stack->AddLayer(FolderClass);
    UClass* const RasterClass = UOdysseyTextureLayerImageRaster::StaticClass();
    Fixture.Child = Stack->AddLayer(RasterClass, Fixture.Folder);
    return Fixture;
}

/** Whether a channel has the expected value, within a tolerance; any value matches when no value is expected. */
bool ChannelMatches(float Actual, TOptional<float> Expected, float InTolerance)
{
    return !Expected.IsSet() || FMath::IsNearlyEqual(Actual, Expected.GetValue(), InTolerance);
}

/** Checks the given channels of every pixel of a whole canvas, when the other channels depend on the blending convention. */
bool CheckChannels(FAutomationTestBase& Test, const FString& What, TConstArrayView<FLinearColor> Pixels,
    TOptional<float> Red, TOptional<float> Green, TOptional<float> Blue, TOptional<float> Alpha)
{
    if (!Test.TestEqual(What + TEXT(": pixel count"), Pixels.Num(), TextureTests::PatternWidth * TextureTests::PatternHeight))
    {
        return false;
    }

    for (int32 Index = 0; Index < Pixels.Num(); ++Index)
    {
        const FLinearColor& Pixel = Pixels[Index];
        const bool bRedMatches = ChannelMatches(Pixel.R, Red, Tolerance);
        const bool bGreenMatches = ChannelMatches(Pixel.G, Green, Tolerance);
        const bool bBlueMatches = ChannelMatches(Pixel.B, Blue, Tolerance);
        const bool bAlphaMatches = ChannelMatches(Pixel.A, Alpha, Tolerance);
        if (!(bRedMatches && bGreenMatches && bBlueMatches && bAlphaMatches))
        {
            const FString PixelText = Pixel.ToString();
            Test.AddError(FString::Printf(TEXT("%s: pixel (%d, %d) got %s"), *What, Index % TextureTests::PatternWidth,
                Index / TextureTests::PatternWidth, *PixelText));
            return false;
        }
    }
    return true;
}
}

// Guards the hand-written FOdysseyLayerStackRenderContext::Clone(), which copies each member by name. The generic copy of
// FOdysseyRenderContext is covered by Odyssey.Rendering.Context.Copy (OdysseyAnimationEditor). To move to OdysseyLayerStack.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureRenderContextCopyTest, "Odyssey.Texture.RenderContext.LayerStackExtensionClones", Odyssey::RenderContextTests::Flags)

/** A copied context holds a copy of every member of the layer stack extension, and changing the copy leaves the original as it is. */
bool FOdysseyTextureRenderContextCopyTest::RunTest(const FString& Parameters)
{
    const FGuid Id = FGuid::NewGuid();
    FOdysseyRenderContext Context;
    FOdysseyLayerStackRenderContext& Extension = Context.FindOrAddExtension<FOdysseyLayerStackRenderContext>();
    // Every member away from its default value, so that a member Clone() forgets reads as its default.
    Extension.bUseDisplayOnlyCurrentLayer = false;
    Extension.bLighttablePass = true;
    FOdysseyLayerPropertiesOverride& LayerOverride = Extension.Overrides.FindOrAdd(Id);
    LayerOverride.Opacity = 0.25f;
    LayerOverride.bApplyToLighttable = true;

    FOdysseyRenderContext ContextCopy = Context;
    if (!TestNotNull(TEXT("The copy holds the extension"), ContextCopy.GetExtension<FOdysseyLayerStackRenderContext>()))
    {
        return false;
    }
    FOdysseyLayerStackRenderContext* Copy = &ContextCopy.FindOrAddExtension<FOdysseyLayerStackRenderContext>();
    TestFalse(TEXT("The copy keeps bUseDisplayOnlyCurrentLayer"), Copy->bUseDisplayOnlyCurrentLayer);
    TestTrue(TEXT("The copy keeps bLighttablePass"), Copy->bLighttablePass);
    const FOdysseyLayerPropertiesOverride* CopiedOverride = Copy->Overrides.Find(Id);
    if (TestNotNull(TEXT("The copy keeps the overrides"), CopiedOverride))
    {
        TestTrue(TEXT("The copied override keeps its opacity"), CopiedOverride->Opacity.IsSet() && FMath::IsNearlyEqual(CopiedOverride->Opacity.GetValue(), 0.25f));
        TestTrue(TEXT("The copied override keeps bApplyToLighttable"), CopiedOverride->bApplyToLighttable);
    }

    Copy->bUseDisplayOnlyCurrentLayer = true;
    Copy->bLighttablePass = false;
    Copy->Overrides.Reset();
    const FOdysseyLayerStackRenderContext* Original = Context.GetExtension<FOdysseyLayerStackRenderContext>();
    if (!TestNotNull(TEXT("The original keeps its extension"), Original))
    {
        return false;
    }
    TestFalse(TEXT("Changing the copy leaves bUseDisplayOnlyCurrentLayer of the original unchanged"), Original->bUseDisplayOnlyCurrentLayer);
    TestTrue(TEXT("Changing the copy leaves bLighttablePass of the original unchanged"), Original->bLighttablePass);
    TestNotNull(TEXT("Changing the copy leaves the overrides of the original unchanged"), Original->Overrides.Find(Id));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureRenderContextOpacityTest, "Odyssey.Texture.RenderContext.OpacityOverride", Odyssey::RenderContextTests::Flags)

/** An opacity override changes the opacity a layer is rendered with in that render only: the opacity of the layer is unchanged. */
bool FOdysseyTextureRenderContextOpacityTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextTests;
    FStackFixture Fixture = MakeStack();
    const float OriginalOpacity = Fixture.Layer->GetOpacity();
    FOdysseyRenderContext Context;
    const FGuid LayerId = Fixture.Layer->GetRenderingId();
    FOdysseyLayerStackRenderContext& LayerContext = AddLayerContext(Context);
    LayerContext.Overrides.FindOrAdd(LayerId).Opacity = 0.5f;
    FOdysseyRenderOverride& LayerOverride = Context.Overrides.FindOrAdd(LayerId);
    LayerOverride.RenderReplacement = Solid(FLinearColor::Red);

    // Red at half opacity over nothing: the red channel depends on whether the result is premultiplied, the others do not.
    const TArray<FLinearColor> Pixels = Read(Fixture.Stack, &Context);
    CheckChannels(*this, TEXT("The parent blends the layer with the overridden opacity"), Pixels, {}, 0.0f, 0.0f, 0.5f);
    TestEqual(TEXT("The opacity of the layer is unchanged"), Fixture.Layer->GetOpacity(), OriginalOpacity);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureRenderContextClearedOverrideTest, "Odyssey.Texture.RenderContext.ClearedOverrideRestoresDocument", Odyssey::RenderContextTests::Flags)

/** Once its override is cleared, by resetting its callbacks and settings or by removing it, a layer renders the document again. */
bool FOdysseyTextureRenderContextClearedOverrideTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextTests;
    FStackFixture Fixture = MakeStack();
    const FGuid Id = Fixture.Layer->GetRenderingId();
    const TArray<FLinearColor> Document = Read(Fixture.Stack, nullptr);
    if (!TestEqual(TEXT("The document renders the whole canvas"), Document.Num(), TextureTests::PatternWidth * TextureTests::PatternHeight))
    {
        return false;
    }

    FOdysseyRenderContext Context;
    FOdysseyLayerStackRenderContext& LayerContext = AddLayerContext(Context);
    FOdysseyRenderOverride& Override = Context.Overrides.FindOrAdd(Id);
    Override.RenderReplacement = Solid(FLinearColor::Red);
    LayerContext.Overrides.FindOrAdd(Id).Opacity = 0.5f;
    const TArray<FLinearColor> Overridden = Read(Fixture.Stack, &Context);
    CheckChannels(*this, TEXT("The override applies"), Overridden, {}, 0.0f, 0.0f, 0.5f);
    FOdysseyRenderOverride& ResetOverride = Context.Overrides.FindOrAdd(Id);
    ResetOverride.RenderReplacement = {};
    LayerContext.Overrides.FindOrAdd(Id).Opacity.Reset();
    const TArray<FLinearColor> ResetPixels = Read(Fixture.Stack, &Context);
    TextureTests::ComparePixels(*this, TEXT("Resetting the override restores the document pixels"), Document, ResetPixels, Tolerance);

    FOdysseyRenderOverride& ReappliedOverride = Context.Overrides.FindOrAdd(Id);
    ReappliedOverride.RenderReplacement = Solid(FLinearColor::Red);
    const TArray<FLinearColor> OverriddenAgain = Read(Fixture.Stack, &Context);
    TextureTests::CheckUniform(*this, TEXT("The override applies again"), OverriddenAgain, FLinearColor::Red, Tolerance);
    Context.Overrides.Remove(Id);
    const TArray<FLinearColor> Removed = Read(Fixture.Stack, &Context);
    TextureTests::ComparePixels(*this, TEXT("Removing the override restores the document pixels"), Document, Removed, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureRenderContextVisibilityTest, "Odyssey.Texture.RenderContext.VisibilityOverride", Odyssey::RenderContextTests::Flags)

/** A visibility override hides a layer in that render, even when its render is replaced. */
bool FOdysseyTextureRenderContextVisibilityTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextTests;
    FStackFixture Fixture = MakeStack();
    const bool bLayerVisible = Fixture.Layer->IsActivated();
    FOdysseyRenderContext Context;
    const FGuid LayerId = Fixture.Layer->GetRenderingId();
    FOdysseyLayerStackRenderContext& LayerContext = AddLayerContext(Context);
    LayerContext.Overrides.FindOrAdd(LayerId).bVisible = false;
    FOdysseyRenderOverride& LayerOverride = Context.Overrides.FindOrAdd(LayerId);
    LayerOverride.RenderReplacement = Solid(FLinearColor::Red);
    // Nothing is left to render: Render_GameThread() clears the target.
    const TArray<FLinearColor> Pixels = Read(Fixture.Stack, &Context);
    TextureTests::CheckUniform(*this, TEXT("A hidden layer renders nothing"), Pixels, FLinearColor::Transparent, Tolerance);
    TestEqual(TEXT("The visibility of the layer is unchanged"), Fixture.Layer->IsActivated(), bLayerVisible);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureRenderContextPreviewTest, "Odyssey.Texture.RenderContext.PreviewIsolatedPerView", Odyssey::RenderContextTests::Flags)

/** The context of a view preview applies to the renders of that view only, until the preview is reset. */
bool FOdysseyTextureRenderContextPreviewTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextTests;
    FStackFixture Fixture = MakeStack();
    const TArray<FLinearColor> Document = Read(Fixture.Stack, nullptr);
    if (!TestEqual(TEXT("The document renders the whole canvas"), Document.Num(), TextureTests::PatternWidth * TextureTests::PatternHeight))
    {
        return false;
    }

    FOdysseyRenderContext Context;
    AddLayerContext(Context);
    const FGuid LayerId = Fixture.Layer->GetRenderingId();
    FOdysseyRenderOverride& LayerOverride = Context.Overrides.FindOrAdd(LayerId);
    LayerOverride.RenderReplacement = Solid(FLinearColor::Red);
    FOdysseyRenderPreview Preview;
    Preview.SetContext(Context);
    const FOdysseyRenderContext& PreviewContext = Preview.GetContext();

    const TArray<FLinearColor> Previewed = Read(Fixture.Stack, &PreviewContext);
    TextureTests::CheckUniform(*this, TEXT("The view shows its preview"), Previewed, FLinearColor::Red, Tolerance);
    const TArray<FLinearColor> OtherView = Read(Fixture.Stack, nullptr);
    TextureTests::ComparePixels(*this, TEXT("Another view shows the document"), Document, OtherView, Tolerance);
    Preview.Reset();
    const TArray<FLinearColor> ResetPreview = Read(Fixture.Stack, &PreviewContext);
    TextureTests::ComparePixels(*this, TEXT("A reset preview shows the document"), Document, ResetPreview, Tolerance);
    return true;
}

// To move to OdysseyRendering: the notifications of a preview need no layer stack nor GPU.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRenderPreviewInvalidationTest, "Odyssey.Rendering.Preview.NotifiesInvalidation", Odyssey::RenderContextTests::Flags)

/** A preview tells its view to render again when its context is set, when it is invalidated and when it is reset. */
bool FOdysseyRenderPreviewInvalidationTest::RunTest(const FString& Parameters)
{
    FOdysseyRenderPreview Preview;
    int32 Notifications = 0;
    FOdysseyRenderPreview::FOnInvalidated& OnInvalidated = Preview.OnInvalidated();
    OnInvalidated.AddLambda([&Notifications](const TArray<FIntRect>&) -> void
    {
        ++Notifications;
    });
    Preview.SetContext(FOdysseyRenderContext());
    TestEqual(TEXT("Setting the context notifies the view"), Notifications, 1);
    Preview.Invalidate({ FIntRect(0, 0, 8, 8) });
    TestEqual(TEXT("Invalidating notifies the view"), Notifications, 2);
    Preview.Reset();
    TestEqual(TEXT("Resetting notifies the view"), Notifications, 3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureRenderContextGroupBlendTest, "Odyssey.Texture.RenderContext.GroupBlendOverrideUsesLowerBackdrop", Odyssey::RenderContextTests::Flags)

/** A blend mode override of a folder blends the render of the folder with the layers below it. */
bool FOdysseyTextureRenderContextGroupBlendTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextTests;
    FStackFixture Fixture = MakeStack();
    const FFolderFixture Folder = AddFolder(Fixture.Stack);
    const EOdysseyBlendMode FolderBlendMode = Folder.Folder->GetBlendMode();
    FOdysseyRenderContext Context;
    const FGuid FolderId = Folder.Folder->GetRenderingId();
    const FGuid LayerId = Fixture.Layer->GetRenderingId();
    const FGuid ChildId = Folder.Child->GetRenderingId();
    FOdysseyLayerStackRenderContext& LayerContext = AddLayerContext(Context);
    LayerContext.Overrides.FindOrAdd(FolderId).BlendMode = EOdysseyBlendMode::Multiply;
    FOdysseyRenderOverride& LayerOverride = Context.Overrides.FindOrAdd(LayerId);
    LayerOverride.RenderReplacement = Solid(FLinearColor::Red);
    FOdysseyRenderOverride& ChildOverride = Context.Overrides.FindOrAdd(ChildId);
    ChildOverride.RenderReplacement = Solid(FLinearColor::Green);
    // Opaque green multiplied with the opaque red below: black. Without the backdrop, the folder would show green.
    const TArray<FLinearColor> Pixels = Read(Fixture.Stack, &Context);
    TextureTests::CheckUniform(*this, TEXT("The folder multiplies the layers below"), Pixels, FLinearColor::Black, Tolerance);
    TestTrue(TEXT("The blend mode of the folder is unchanged"), Folder.Folder->GetBlendMode() == FolderBlendMode);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureRenderContextFilterTest, "Odyssey.Texture.RenderContext.FilterSkipsRejectedLayers", Odyssey::RenderContextTests::Flags)

/** The filter of a context skips the layers it rejects, and keeps the others, including the children of the folders it keeps. */
bool FOdysseyTextureRenderContextFilterTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextTests;
    FStackFixture Fixture = MakeStack();
    const FFolderFixture Folder = AddFolder(Fixture.Stack);
    FOdysseyRenderContext Context;
    const FGuid LayerId = Fixture.Layer->GetRenderingId();
    const FGuid ChildId = Folder.Child->GetRenderingId();
    FOdysseyLayerStackRenderContext& LayerContext = AddLayerContext(Context);
    LayerContext.Overrides.FindOrAdd(ChildId).Opacity = 0.5f;
    FOdysseyRenderOverride& LayerOverride = Context.Overrides.FindOrAdd(LayerId);
    LayerOverride.RenderReplacement = Solid(FLinearColor::Red);
    FOdysseyRenderOverride& ChildOverride = Context.Overrides.FindOrAdd(ChildId);
    ChildOverride.RenderReplacement = Solid(FLinearColor::Green);
    const FGuid ExcludedId = LayerId;
    Context.Filter = [ExcludedId](const IOdysseyTextureRenderingAbility& Node, const TArray<const IOdysseyTextureRenderingAbility*>&) -> bool
    {
        return Node.GetRenderingId() != ExcludedId;
    };
    // Half transparent green over nothing: no red, and half alpha. The rejected red layer would make it opaque.
    const TArray<FLinearColor> Pixels = Read(Fixture.Stack, &Context);
    CheckChannels(*this, TEXT("The rejected layer is skipped, the child of the kept folder is rendered"), Pixels, 0.0f, {}, 0.0f, 0.5f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureRenderContextRejectAllTest, "Odyssey.Texture.RenderContext.FilterRejectingAllRendersNothing", Odyssey::RenderContextTests::Flags)

/** A filter rejecting every node renders nothing. */
bool FOdysseyTextureRenderContextRejectAllTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextTests;
    FStackFixture Fixture = MakeStack();
    FOdysseyRenderContext Context;
    AddLayerContext(Context);
    Context.Filter = [](const IOdysseyTextureRenderingAbility&, const TArray<const IOdysseyTextureRenderingAbility*>&) -> bool
    {
        return false;
    };
    // Nothing is left to render: Render_GameThread() clears the target.
    const TArray<FLinearColor> Pixels = Read(Fixture.Stack, &Context);
    TextureTests::CheckUniform(*this, TEXT("An empty selection renders nothing"), Pixels, FLinearColor::Transparent, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureRenderContextInheritsAlphaTest, "Odyssey.Texture.RenderContext.InheritsAlphaOverrideClipsToFolder", Odyssey::RenderContextTests::Flags)

/**
 * An inherits-alpha override clips a layer to the layers below it in its folder, which is composed on its own:
 * the only child of a folder is clipped to nothing, whatever lies below the folder.
 */
bool FOdysseyTextureRenderContextInheritsAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextTests;
    FStackFixture Fixture = MakeStack();
    const FFolderFixture Folder = AddFolder(Fixture.Stack);
    const bool bChildInheritsAlpha = Folder.Child->GetInheritsAlpha();
    FOdysseyRenderContext Context;
    const FGuid LayerId = Fixture.Layer->GetRenderingId();
    const FGuid ChildId = Folder.Child->GetRenderingId();
    FOdysseyLayerStackRenderContext& LayerContext = AddLayerContext(Context);
    LayerContext.Overrides.FindOrAdd(ChildId).bInheritsAlpha = true;
    FOdysseyRenderOverride& LayerOverride = Context.Overrides.FindOrAdd(LayerId);
    LayerOverride.RenderReplacement = Solid(FLinearColor::Red);
    FOdysseyRenderOverride& ChildOverride = Context.Overrides.FindOrAdd(ChildId);
    ChildOverride.RenderReplacement = Solid(FLinearColor::Green);
    // The folder renders nothing: only the opaque red layer below it shows. Clipped to the red layer, the child would show green.
    const TArray<FLinearColor> Pixels = Read(Fixture.Stack, &Context);
    TextureTests::CheckUniform(*this, TEXT("The child is clipped to its empty folder"), Pixels, FLinearColor::Red, Tolerance);
    TestEqual(TEXT("The inherits-alpha setting of the child is unchanged"), Folder.Child->GetInheritsAlpha(), bChildInheritsAlpha);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureRenderContextFolderContentTest, "Odyssey.Texture.RenderContext.FolderContentReplacement", Odyssey::RenderContextTests::Flags)

/** A content replacement of a folder takes the place of its children, and is blended with the folder settings. */
bool FOdysseyTextureRenderContextFolderContentTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextTests;
    FStackFixture Fixture = MakeStack();
    const FFolderFixture Folder = AddFolder(Fixture.Stack);
    FOdysseyRenderContext Context;
    AddLayerContext(Context);
    const FGuid LayerId = Fixture.Layer->GetRenderingId();
    const FGuid ChildId = Folder.Child->GetRenderingId();
    const FGuid FolderId = Folder.Folder->GetRenderingId();
    FOdysseyRenderOverride& LayerOverride = Context.Overrides.FindOrAdd(LayerId);
    LayerOverride.RenderReplacement = Solid(FLinearColor::Red);
    FOdysseyRenderOverride& ChildOverride = Context.Overrides.FindOrAdd(ChildId);
    ChildOverride.RenderReplacement = Solid(FLinearColor::Green);
    FOdysseyRenderOverride& FolderOverride = Context.Overrides.FindOrAdd(FolderId);
    FolderOverride.ContentReplacement = Solid(FLinearColor::Blue);
    // Opaque blue over the red layer; the green child would show if the folder rendered its children.
    const TArray<FLinearColor> Pixels = Read(Fixture.Stack, &Context);
    TextureTests::CheckUniform(*this, TEXT("The folder shows its content replacement"), Pixels, FLinearColor::Blue, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureRenderContextStackReplacementTest, "Odyssey.Texture.RenderContext.StackRenderReplacement", Odyssey::RenderContextTests::Flags)

/** A render replacement of the layer stack takes the place of all its layers. */
bool FOdysseyTextureRenderContextStackReplacementTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextTests;
    FStackFixture Fixture = MakeStack();
    FOdysseyRenderContext Context;
    AddLayerContext(Context);
    const FGuid StackId = Fixture.Stack->GetRenderingId();
    FOdysseyRenderOverride& StackOverride = Context.Overrides.FindOrAdd(StackId);
    StackOverride.RenderReplacement = Solid(FLinearColor::Blue);
    const TArray<FLinearColor> Pixels = Read(Fixture.Stack, &Context);
    TextureTests::CheckUniform(*this, TEXT("The stack shows its replacement"), Pixels, FLinearColor::Blue, Tolerance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureRenderContextDisplayOnlyCurrentLayerTest, "Odyssey.Texture.RenderContext.DisplayOnlyCurrentLayerDimsEditorRendersOnly", Odyssey::RenderContextTests::Flags)

/**
 * "Display only current layer" dims the other layers in editor renders only: final renders, such as baked animation frames,
 * show every layer at its own opacity.
 */
bool FOdysseyTextureRenderContextDisplayOnlyCurrentLayerTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RenderContextTests;
    const FStackFixture Fixture = MakeStack();
    const FFolderFixture Folder = AddFolder(Fixture.Stack);
    Fixture.Stack->SetCurrentLayer(Folder.Child);
    Fixture.Stack->SetDisplayOnlyCurrentLayer(true);
    Fixture.Stack->SetOtherLayersOpacity(50.0f);
    FOdysseyRenderContext Context;
    const FGuid LayerId = Fixture.Layer->GetRenderingId();
    FOdysseyRenderOverride& LayerOverride = Context.Overrides.FindOrAdd(LayerId);
    LayerOverride.RenderReplacement = Solid(FLinearColor::Red);

    // The current layer is empty: only the opaque red layer, which is not current, shows.
    const TArray<FLinearColor> Final = ReadAs(Fixture.Stack, EOdysseyRenderingType::Render, &Context);
    TextureTests::CheckUniform(*this, TEXT("A final render does not dim the other layers"), Final, FLinearColor::Red, Tolerance);
    const TArray<FLinearColor> Editor = ReadAs(Fixture.Stack, EOdysseyRenderingType::Editor, &Context);
    CheckChannels(*this, TEXT("An editor render dims the other layers"), Editor, {}, 0.0f, 0.0f, 0.5f);
    return true;
}
#endif
