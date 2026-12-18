// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/AutomationTest.h"
#include "TextureCompiler.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyRenderingAbility.h"
#include "OdysseyTextureLayerImageVector.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTiledImage.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorContent.h"
#include "OdysseyVectorLayer.h"
#include "Tests/OdysseyTextureTestUtils.h"

namespace Odyssey::TextureCoreVectorTests
{
namespace TextureTests = Odyssey::TextureTests;
using TextureTests::AddFilledVectorLayer;
using TextureTests::AddVectorLayer;
using TextureTests::CheckUniform;
using TextureTests::CheckUniformBytes;
using TextureTests::ESRGBChangeNotification;
using TextureTests::Fill;
using TextureTests::FindVectorLayer;
using TextureTests::GetLayerStack;
using TextureTests::Linear;
using TextureTests::MakeTexture;
using TextureTests::Monochrome;
using TextureTests::OtherFill;
using TextureTests::ReadEditorNode;
using TextureTests::ReadNode;
using TextureTests::ReadTextureBytes;
using TextureTests::ReadTiledImage;
using TextureTests::SetSRGB;
using TextureTests::SetSceneColor;
using TextureTests::StackTolerance;
using TextureTests::Stacked;
using TextureTests::Tolerance;
constexpr int32 Width = TextureTests::PatternWidth;
constexpr int32 Height = TextureTests::PatternHeight;
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

/** Checks the color of a pixel of a render of the default size. */
void CheckPixel(FAutomationTestBase& Test, const FString& What, const TArray<FLinearColor>& Pixels, FIntPoint Pixel, const FLinearColor& Expected, float InTolerance)
{
    if (!Test.TestEqual(What + TEXT(": pixel count"), Pixels.Num(), Width * Height))
    {
        return;
    }
    const FLinearColor& Actual = Pixels[Pixel.Y * Width + Pixel.X];
    Test.TestTrue(FString::Printf(TEXT("%s: pixel (%d, %d) expected %s, got %s"), *What, Pixel.X, Pixel.Y, *Expected.ToString(), *Actual.ToString()),
        Actual.Equals(Expected, InTolerance));
}

/**
 * Adds to the layer stack of a texture a vector layer whose tiles are outdated: they hold Fill, while the scene,
 * changed without a redraw request, holds OtherFill. Only a new render of the whole canvas shows OtherFill.
 */
UOdysseyTextureLayerImageVector* AddVectorLayerWithOutdatedTiles(TNotNull<UTexture2D*> Texture)
{
    UOdysseyTextureLayerStack* const Stack = GetLayerStack(Texture);
    UOdysseyTextureLayerImageVector* const Layer = AddVectorLayer(Stack);
    SetSceneColor(Layer, Fill);
    // Renders the tiles of the final render.
    ReadNode(Layer);
    SetSceneColor(Layer, OtherFill, false);
    return Layer;
}

/** Names the encoding of a texture in the messages of the tests. */
FString DescribeEncoding(EGammaSpace GammaSpace)
{
    if (GammaSpace == EGammaSpace::sRGB)
    {
        return TEXT("sRGB texture");
    }
    return TEXT("linear texture");
}

int32 CountRenderTargets()
{
    int32 Count = 0;
    for (TObjectIterator<UTextureRenderTarget2D> It; It; ++It)
    {
        ++Count;
    }
    return Count;
}

/** Counts the notifications of a changed render of a node. */
struct FRenderingChangedCounter
{
    explicit FRenderingChangedCounter(const FGuid& InId)
        : Id(InId)
    {
        Handle = IOdysseyRenderingAbility::OnRenderingChangedDelegate().AddLambda([this](const FOdysseyRenderingChangedEvent& Event)
        {
            if (Event.GetId() == Id)
            {
                ++(EnumHasAnyFlags(Event.GetFlags(), EOdysseyRenderingChangeFlags::Interactive) ? Interactive : NonInteractive);
            }
        });
    }

    ~FRenderingChangedCounter()
    {
        IOdysseyRenderingAbility::OnRenderingChangedDelegate().Remove(Handle);
    }

    FGuid Id;
    int32 Interactive = 0;
    int32 NonInteractive = 0;
    FDelegateHandle Handle;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorStackRenderTest, "Odyssey.Texture.Vector.StackRender", Odyssey::TextureCoreVectorTests::Flags)

/**
 * A vector layer renders its scene when the layer stack is first displayed, not before: the stack shows the scene,
 * and the tiles of the layer hold its linear colors.
 */
bool FOdysseyTextureVectorStackRenderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreVectorTests;
    for (const EGammaSpace GammaSpace : { EGammaSpace::Linear, EGammaSpace::sRGB })
    {
        const bool bSRGB = GammaSpace == EGammaSpace::sRGB;
        const FString Encoding = DescribeEncoding(GammaSpace);
        UPackage* const TransientPackage = GetTransientPackage();
        UTexture2D* const NewTexture = MakeTexture(TransientPackage, bSRGB);
        TStrongObjectPtr<UTexture2D> Texture(NewTexture);
        UOdysseyTextureLayerStack* const Stack = GetLayerStack(NewTexture);
        UOdysseyTextureLayerImageVector* const Layer = AddFilledVectorLayer(NewTexture);
        const FOdysseyVectorContent& Content = Layer->GetVectorContent();
        const UOdysseyTiledImage* const ImageBeforeDisplay = Content.GetTiledImage();
        TestNull(Encoding + TEXT(": the scene is not rendered before it is displayed"), ImageBeforeDisplay);

        UOdysseyLayer* const Root = Stack->GetLayerRoot();
        const TArray<FLinearColor> StackPixels = ReadNode(Root);
        const FLinearColor ExpectedStacked = Stacked(Fill);
        const float StackPrecision = StackTolerance(bSRGB);
        CheckUniform(*this, Encoding + TEXT(": the stack shows the scene of its vector layer"), StackPixels, ExpectedStacked, StackPrecision);
        const UOdysseyTiledImage* const Image = Content.GetTiledImage();
        if (!TestNotNull(Encoding + TEXT(": the render is held by a tiled image"), Image))
        {
            return false;
        }
        const TArray<FLinearColor> ImagePixels = ReadTiledImage(Image);
        const FLinearColor Expected = Linear(Fill, bSRGB);
        const float Precision = Tolerance(bSRGB);
        CheckUniform(*this, Encoding + TEXT(": the tiles hold the linear colors of the scene"), ImagePixels, Expected, Precision);
        // Decoded colors need half floats; the bytes of a linear texture are its linear colors.
        EOdysseyTiledImageFormat ExpectedFormat = EOdysseyTiledImageFormat::RGBA8;
        if (bSRGB)
        {
            ExpectedFormat = EOdysseyTiledImageFormat::RGBA16F;
        }
        const EOdysseyTiledImageFormat ImageFormat = Image->GetFormat();
        TestEqual(Encoding + TEXT(": the tiles hold linear colors"), ImageFormat, ExpectedFormat);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorDuplicateTest, "Odyssey.Texture.Vector.Duplicate", Odyssey::TextureCoreVectorTests::Flags)

/**
 * The duplicate of a texture whose vector layer is rendered gets its own scene and no render: it renders the same pixels
 * into its own image when displayed, and the edits of its scene do not change the original.
 */
bool FOdysseyTextureVectorDuplicateTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreVectorTests;
    for (const EGammaSpace GammaSpace : { EGammaSpace::Linear, EGammaSpace::sRGB })
    {
        const bool bSRGB = GammaSpace == EGammaSpace::sRGB;
        const FString Encoding = DescribeEncoding(GammaSpace);
        UPackage* const TransientPackage = GetTransientPackage();
        UTexture2D* const NewTexture = MakeTexture(TransientPackage, bSRGB);
        TStrongObjectPtr<UTexture2D> Texture(NewTexture);
        UOdysseyTextureLayerStack* const Stack = GetLayerStack(NewTexture);
        UOdysseyTextureLayerImageVector* const Layer = AddFilledVectorLayer(NewTexture);
        UOdysseyLayer* const Root = Stack->GetLayerRoot();
        // Displays the stack, which renders the scene of the original.
        ReadNode(Root);
        const FOdysseyVectorContent& Content = Layer->GetVectorContent();
        const UOdysseyTiledImage* const Image = Content.GetTiledImage();
        if (!TestNotNull(Encoding + TEXT(": the render is held by a tiled image"), Image))
        {
            return false;
        }

        UTexture2D* const NewDuplicate = DuplicateObject<UTexture2D>(NewTexture, TransientPackage);
        TStrongObjectPtr<UTexture2D> Duplicate(NewDuplicate);
        UOdysseyTextureLayerStack* const DuplicateStack = GetLayerStack(NewDuplicate);
        UOdysseyTextureLayerImageVector* const DuplicateLayer = FindVectorLayer(DuplicateStack);
        if (!TestNotNull(Encoding + TEXT(": the duplicate has a vector layer"), DuplicateLayer))
        {
            return false;
        }
        const FOdysseyVectorContent& DuplicateContent = DuplicateLayer->GetVectorContent();
        const UOdysseyTiledImage* const DuplicateImageBeforeDisplay = DuplicateContent.GetTiledImage();
        TestNull(Encoding + TEXT(": the render is not duplicated"), DuplicateImageBeforeDisplay);
        const TSharedPtr<FOdysseyVectorCell> Cell = Layer->GetVectorCell();
        const TSharedPtr<FOdysseyVectorCell> DuplicateCell = DuplicateLayer->GetVectorCell();
        TestTrue(Encoding + TEXT(": the duplicate has its own scene"), DuplicateCell != Cell);
        UOdysseyLayer* const DuplicateRoot = DuplicateStack->GetLayerRoot();
        const TArray<FLinearColor> DuplicatePixels = ReadNode(DuplicateRoot);
        const FLinearColor ExpectedStacked = Stacked(Fill);
        const float StackPrecision = StackTolerance(bSRGB);
        CheckUniform(*this, Encoding + TEXT(": the duplicate shows the duplicated scene"), DuplicatePixels, ExpectedStacked, StackPrecision);
        const UOdysseyTiledImage* const DuplicateImage = DuplicateContent.GetTiledImage();
        if (TestNotNull(Encoding + TEXT(": the duplicate renders into a tiled image"), DuplicateImage))
        {
            TestTrue(Encoding + TEXT(": the duplicate renders into its own image"), DuplicateImage != Image);
        }

        // The content of the duplicate follows the scene of the duplicate.
        SetSceneColor(DuplicateLayer, OtherFill);
        const TArray<FLinearColor> EditedDuplicatePixels = ReadNode(DuplicateRoot);
        const FLinearColor ExpectedEdited = Stacked(OtherFill);
        CheckUniform(*this, Encoding + TEXT(": the duplicate shows the edits of its scene"), EditedDuplicatePixels, ExpectedEdited, StackPrecision);
        const TArray<FLinearColor> OriginalPixels = ReadNode(Root);
        CheckUniform(*this, Encoding + TEXT(": the original is not changed by the edits of the duplicate"), OriginalPixels, ExpectedStacked, StackPrecision);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorDisplayOptionsFinalRenderTest, "Odyssey.Texture.Vector.DisplayOptionsKeepFinalRender", Odyssey::TextureCoreVectorTests::Flags)

/**
 * The display options change the editor renders only: while they are toggled and the editor renders are drawn,
 * the final render keeps its tiles, which show the scene in its colors as it was last rendered.
 */
bool FOdysseyTextureVectorDisplayOptionsFinalRenderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreVectorTests;
    const float Precision = Tolerance(false);
    UPackage* const TransientPackage = GetTransientPackage();
    UTexture2D* const NewTexture = MakeTexture(TransientPackage, false);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
    SetSceneColor(Layer, Fill);
    const TArray<FLinearColor> Final = ReadNode(Layer);
    const FLinearColor ExpectedFill = Linear(Fill, false);
    CheckUniform(*this, TEXT("The final render shows the scene in its colors"), Final, ExpectedFill, Precision);
    // The scene changes without a redraw request: tiles of the final render written again would show OtherFill instead of Fill.
    SetSceneColor(Layer, OtherFill, false);

    Layer->SetIsColored(false);
    const TArray<FLinearColor> Uncolored = ReadEditorNode(Layer);
    const FLinearColor ExpectedMonochrome = Linear(Monochrome, false);
    CheckUniform(*this, TEXT("The editor render shows the scene without its colors"), Uncolored, ExpectedMonochrome, Precision);
    Layer->SetIsWireframe(true);
    const TArray<FLinearColor> Wireframe = ReadEditorNode(Layer);
    CheckUniform(*this, TEXT("The editor render shows the wireframe of the uncolored scene"), Wireframe, ExpectedMonochrome, Precision);
    const TArray<FLinearColor> FinalWithOptions = ReadNode(Layer);
    CheckUniform(*this, TEXT("The final render still shows the scene in its colors"), FinalWithOptions, ExpectedFill, Precision);
    Layer->SetIsColored(true);
    Layer->SetIsWireframe(false);
    const TArray<FLinearColor> EditorWithoutOptions = ReadEditorNode(Layer);
    CheckUniform(*this, TEXT("Without display options, the editor render shows the scene in its colors"), EditorWithoutOptions, ExpectedFill, Precision);
    const TArray<FLinearColor> FinalWithoutOptions = ReadNode(Layer);
    CheckUniform(*this, TEXT("Toggling the display options writes no tile of the final render"), FinalWithoutOptions, ExpectedFill, Precision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorTilesKeptTest, "Odyssey.Texture.Vector.TilesKeptWithoutRedrawRequest", Odyssey::TextureCoreVectorTests::Flags)

/** The rendered tiles are kept until the scene asks for a redraw: a scene changed without telling the layer is not rendered again. */
bool FOdysseyTextureVectorTilesKeptTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreVectorTests;
    const float Precision = Tolerance(false);
    UPackage* const TransientPackage = GetTransientPackage();
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(TransientPackage, false));
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
    SetSceneColor(Layer, Fill);
    CheckUniform(*this, TEXT("The colored scene is rendered"), ReadNode(Layer), Linear(Fill, false), Precision);

    SetSceneColor(Layer, OtherFill, false);
    CheckUniform(*this, TEXT("Without a redraw request, the tiles are kept"), ReadNode(Layer), Linear(Fill, false), Precision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorColoredToggleTest, "Odyssey.Texture.Vector.ColoredToggleRendersWholeCanvas", Odyssey::TextureCoreVectorTests::Flags)

/**
 * Turning the colors off renders the whole canvas of the editor render, though the scene asked for no redraw;
 * turning them on again shows the kept tiles of the final render, which editor renders show without display options.
 */
bool FOdysseyTextureVectorColoredToggleTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreVectorTests;
    const float Precision = Tolerance(false);
    UPackage* const TransientPackage = GetTransientPackage();
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(TransientPackage, false));
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayerWithOutdatedTiles(Texture.Get());

    Layer->SetIsColored(false);
    const TArray<FLinearColor> Uncolored = ReadEditorNode(Layer);
    const FLinearColor ExpectedMonochrome = Linear(Monochrome, false);
    CheckUniform(*this, TEXT("An uncolored scene is drawn with its monochrome color on the whole canvas"), Uncolored, ExpectedMonochrome, Precision);
    Layer->SetIsColored(true);
    const TArray<FLinearColor> Colored = ReadEditorNode(Layer);
    const FLinearColor ExpectedFill = Linear(Fill, false);
    CheckUniform(*this, TEXT("Without display options, editor renders show the kept tiles of the final render"), Colored, ExpectedFill, Precision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorWireframeToggleTest, "Odyssey.Texture.Vector.WireframeToggleRendersWholeCanvas", Odyssey::TextureCoreVectorTests::Flags)

/**
 * Turning the wireframe on renders the whole canvas of the editor render, which shows a scene changed without a redraw request;
 * turning it off shows the kept tiles of the final render again.
 */
bool FOdysseyTextureVectorWireframeToggleTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreVectorTests;
    const float Precision = Tolerance(false);
    UPackage* const TransientPackage = GetTransientPackage();
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(TransientPackage, false));
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayerWithOutdatedTiles(Texture.Get());

    Layer->SetIsWireframe(true);
    // The scene has no path: the wireframe draws nothing over the background.
    const TArray<FLinearColor> Wireframe = ReadEditorNode(Layer);
    const FLinearColor ExpectedOtherFill = Linear(OtherFill, false);
    CheckUniform(*this, TEXT("The wireframe toggle renders the editor render on the whole canvas"), Wireframe, ExpectedOtherFill, Precision);
    Layer->SetIsWireframe(false);
    const TArray<FLinearColor> WithoutWireframe = ReadEditorNode(Layer);
    const FLinearColor ExpectedFill = Linear(Fill, false);
    CheckUniform(*this, TEXT("Turning the wireframe off shows the kept tiles of the final render again"), WithoutWireframe, ExpectedFill, Precision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorCanvasResizeTest,"Odyssey.Texture.Vector.CanvasResize", Odyssey::TextureCoreVectorTests::Flags)

/** When the texture changes size, the vector layer renders its scene again on the whole new canvas, and drops the tiles of the former one. */
bool FOdysseyTextureVectorCanvasResizeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreVectorTests;
    const float Precision = Tolerance(false);
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(GetTransientPackage(), false));
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
    SetSceneColor(Layer, Fill);
    CheckUniform(*this, TEXT("The scene is rendered on the canvas"), ReadNode(Layer), Linear(Fill, false), Precision);
    const UOdysseyTiledImage* Image = Layer->GetVectorContent().GetTiledImage();
    if (!TestNotNull(TEXT("The render is held by a tiled image"), Image))
    {
        return false;
    }
    // The tiles cover the canvas: their bounds are its size rounded up to whole tiles, whatever the size of the tiles.
    const int32 TileSize = Image->GetTileSize();
    const int32 CoveredWidth = FMath::DivideAndRoundUp(Width, TileSize) * TileSize;
    const int32 CoveredHeight = FMath::DivideAndRoundUp(Height, TileSize) * TileSize;
    const FIntRect ExpectedBounds(0, 0, CoveredWidth, CoveredHeight);
    const FIntRect Bounds = Image->GetTileBounds();
    TestTrue(FString::Printf(TEXT("The tiles cover the canvas, expected %s, got %s"), *ExpectedBounds.ToString(), *Bounds.ToString()),
        Bounds == ExpectedBounds);

    // Wider and shorter: pixels beyond the former width, and fewer tile rows.
    const FIntPoint NewSize(101, 45);
    Texture->Source.Init(NewSize.X, NewSize.Y, 1, 1, TSF_BGRA8);
    CheckUniform(*this, TEXT("The scene is rendered on the whole resized canvas"), ReadNode(Layer, NewSize), Linear(Fill, false), Precision, NewSize);
    // The same derivation for the resized canvas: with the current tiles, one row of tiles fewer than the former canvas.
    const int32 ResizedCoveredWidth = FMath::DivideAndRoundUp(NewSize.X, TileSize) * TileSize;
    const int32 ResizedCoveredHeight = FMath::DivideAndRoundUp(NewSize.Y, TileSize) * TileSize;
    const FIntRect ExpectedResizedBounds(0, 0, ResizedCoveredWidth, ResizedCoveredHeight);
    const FIntRect ResizedBounds = Image->GetTileBounds();
    TestTrue(FString::Printf(TEXT("The tiles of the former canvas are dropped, expected %s, got %s"), *ExpectedResizedBounds.ToString(),
        *ResizedBounds.ToString()), ResizedBounds == ExpectedResizedBounds);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorNewLayerBytesTest, "Odyssey.Texture.Vector.NewLayerWritesRenderBytes", Odyssey::TextureCoreVectorTests::Flags)

/**
 * The texture gets the bytes of the render of a new vector layer, whether it is sRGB or linear: the scene holds the bytes of the texture,
 * decoded into the tiles of the render when they are sRGB encoded colors.
 * Odyssey.Texture.Vector.ReloadWritesRenderBytes checks the same bytes after a real load from disk.
 */
bool FOdysseyTextureVectorNewLayerBytesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreVectorTests;
    UPackage* const TransientPackage = GetTransientPackage();
    for (const EGammaSpace GammaSpace : { EGammaSpace::sRGB, EGammaSpace::Linear })
    {
        const bool bSRGB = GammaSpace == EGammaSpace::sRGB;
        TStrongObjectPtr<UTexture2D> Texture(MakeTexture(TransientPackage, bSRGB));
        UTexture2D* const TextureObject = Texture.Get();
        UOdysseyTextureLayerStack* const Stack = GetLayerStack(TextureObject);
        UOdysseyTextureLayerImageVector* const Layer = AddVectorLayer(Stack);
        // The background of the scene fills the canvas and hides the pattern of the texture: every byte of the texture is Fill.
        SetSceneColor(Layer, Fill);
        const FString Encoding = DescribeEncoding(GammaSpace);
        const TArray<FColor> Bytes = ReadTextureBytes(TextureObject);
        CheckUniformBytes(*this, FString::Printf(TEXT("A new vector layer of a %s writes the bytes of its render"), *Encoding), Bytes, Fill);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorSRGBChangeTest, "Odyssey.Texture.Vector.SRGBChangeKeepsBytes", Odyssey::TextureCoreVectorTests::Flags)

/** Changing the sRGB setting of a texture keeps the bytes of the render of its vector layers: their tiles follow the new encoding. */
bool FOdysseyTextureVectorSRGBChangeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreVectorTests;
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(GetTransientPackage(), true));
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
    SetSceneColor(Layer, Fill);
    CheckUniformBytes(*this, TEXT("An sRGB texture gets the bytes of the render"), ReadTextureBytes(Texture.Get()), Fill);
    if (!TestNotNull(TEXT("The render is held by a tiled image"), Layer->GetVectorContent().GetTiledImage()))
    {
        return false;
    }
    TestEqual(TEXT("The render of an sRGB texture is decoded"), Layer->GetVectorContent().GetTiledImage()->GetFormat(), EOdysseyTiledImageFormat::RGBA16F);

    SetSRGB(Texture.Get(), false, ESRGBChangeNotification::PreAndPostEditChange);
    CheckUniformBytes(*this, TEXT("Bytes are kept when sRGB is turned off"), ReadTextureBytes(Texture.Get()), Fill);
    TestEqual(TEXT("The render of a linear texture holds its bytes"), Layer->GetVectorContent().GetTiledImage()->GetFormat(), EOdysseyTiledImageFormat::RGBA8);

    SetSRGB(Texture.Get(), true, ESRGBChangeNotification::PreAndPostEditChange);
    CheckUniformBytes(*this, TEXT("Bytes are kept when sRGB is turned on"), ReadTextureBytes(Texture.Get()), Fill);
    TestEqual(TEXT("The render is decoded again"), Layer->GetVectorContent().GetTiledImage()->GetFormat(), EOdysseyTiledImageFormat::RGBA16F);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorInteractiveTest, "Odyssey.Texture.Vector.InteractiveRedraws", Odyssey::TextureCoreVectorTests::Flags)

/**
 * Interactive redraws of the scene are shown by the views through one edit session, without changing the tiles nor creating render targets.
 * The final redraw ends the session without changing the tiles: the areas it showed and the final area are rendered into the tiles when displayed.
 */
bool FOdysseyTextureVectorInteractiveTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreVectorTests;
    const float Precision = Tolerance(false);
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(GetTransientPackage(), false));
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
    SetSceneColor(Layer, Fill);
    CheckUniform(*this, TEXT("The scene is rendered"), ReadNode(Layer), Linear(Fill, false), Precision);
    const UOdysseyTiledImage* Image = Layer->GetVectorContent().GetTiledImage();
    if (!TestNotNull(TEXT("The render is held by a tiled image"), Image))
    {
        return false;
    }
    const FGuid Id = Layer->GetRenderingId();
    FRenderingChangedCounter Changes(Id);

    // A tool drags over the canvas: each step invalidates the area it changed.
    FOdysseyVectorCell* Cell = Layer->GetVectorCell().Get();
    SetSceneColor(Layer, OtherFill, false);
    UTextureRenderTarget2D* SessionTarget = nullptr;
    int32 RenderTargets = 0;
    for (int32 Step = 0; Step < 5; ++Step)
    {
        Cell->InvalidateRect(::ULIS::FRectD(10 + 2 * Step, 12, 8, 8));
        Cell->GetLayer()->RequestRedraw(Cell, FOdysseyVectorCell::REDRAW_INTERACTIVE);
        TSharedPtr<FOdysseyRasterEditSession> Session = FOdysseyRasterEditSession::Find(Id);
        if (!TestTrue(FString::Printf(TEXT("Step %d: an edit session shows the interactive redraws"), Step), Session.IsValid()))
        {
            return false;
        }

        if (!TestTrue(FString::Printf(TEXT("Step %d: the edit session is active"), Step), Session->IsActive()))
        {
            return false;
        }
        if (Step == 0)
        {
            SessionTarget = Session->GetTarget();
            RenderTargets = CountRenderTargets();
        }
        else
        {
            TestTrue(FString::Printf(TEXT("Step %d: the redraws are shown by the same session"), Step), Session->GetTarget() == SessionTarget);
            TestEqual(FString::Printf(TEXT("Step %d: no render target is created"), Step), CountRenderTargets(), RenderTargets);
        }
    }
    // The tiles were rendered with Fill, and the session shows OtherFill: tiles written during the interaction would hold OtherFill.
    const TArray<FLinearColor> TilePixels = ReadTiledImage(Image);
    const FLinearColor ExpectedTiles = Linear(Fill, false);
    CheckUniform(*this, TEXT("The tiles are unchanged during the interaction"), TilePixels, ExpectedTiles, Precision);
    TestEqual(TEXT("The owner is not told of a committed change during the interaction"), Changes.NonInteractive, 0);

    const TArray<FLinearColor> Preview = ReadNode(Layer);
    CheckPixel(*this, TEXT("The views show the interactive redraws"), Preview, FIntPoint(14, 15), Linear(OtherFill, false), Precision);
    CheckPixel(*this, TEXT("The views show the tiles outside the redrawn areas"), Preview, FIntPoint(60, 50), Linear(Fill, false), Precision);
    const TArray<FLinearColor> HiddenPixels = ReadNode(Layer, FIntPoint(Width, Height), TextureTests::EEditSessionDisplay::Hidden);
    const FLinearColor Expected = Linear(Fill, false);
    CheckPixel(*this, TEXT("Renders other than the views show the tiles"), HiddenPixels, FIntPoint(14, 15), Expected, Precision);
    TWeakObjectPtr<UTextureRenderTarget2D> WeakTarget(SessionTarget);
    SessionTarget = nullptr;

    // The release redraws a last area only.
    Cell->InvalidateRect(::ULIS::FRectD(50, 40, 6, 6));
    Cell->GetLayer()->RequestRedraw(Cell, 0);
    TestFalse(TEXT("The final redraw ends the edit session"), FOdysseyRasterEditSession::Find(Id).IsValid());
    TestEqual(TEXT("The owner is told of the change once"), Changes.NonInteractive, 1);
    // Read from the tiles alone, which displays nothing. The scene holds OtherFill: tiles rendered by the final redraw would hold OtherFill.
    const TArray<FLinearColor> TilesBeforeDisplay = ReadTiledImage(Image);
    CheckUniform(*this, TEXT("The tiles are rendered when displayed"), TilesBeforeDisplay, ExpectedTiles, Precision);

    const TArray<FLinearColor> Committed = ReadNode(Layer, FIntPoint(Width, Height), TextureTests::EEditSessionDisplay::Hidden);
    CheckPixel(*this, TEXT("The tiles hold the areas shown by the session"), Committed, FIntPoint(14, 15), Linear(OtherFill, false), Precision);
    CheckPixel(*this, TEXT("The tiles hold the area of the final redraw"), Committed, FIntPoint(52, 42), Linear(OtherFill, false), Precision);
    CheckPixel(*this, TEXT("The tiles keep the areas no redraw asked for"), Committed, FIntPoint(2, 60), Linear(Fill, false), Precision);

    CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
    TestFalse(TEXT("The render target of the ended session is released"), WeakTarget.IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorGarbageCollectionTest, "Odyssey.Texture.Vector.GarbageCollection", Odyssey::TextureCoreVectorTests::Flags)

/**
 * The vector content keeps its image alive while the layer lives, and does not keep the layer alive: both are collected with the texture.
 */
bool FOdysseyTextureVectorGarbageCollectionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureCoreVectorTests;
    const float Precision = Tolerance(false);
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(GetTransientPackage(), false));
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
    SetSceneColor(Layer, Fill);
    CheckUniform(*this, TEXT("The scene is rendered"), ReadNode(Layer), Linear(Fill, false), Precision);
    TWeakObjectPtr<const UOdysseyTiledImage> Image(Layer->GetVectorContent().GetTiledImage());
    TWeakObjectPtr<UOdysseyTextureLayerImageVector> WeakLayer(Layer);
    TestTrue(TEXT("The render is held by a tiled image"), Image.IsValid());

    CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
    if (TestTrue(TEXT("The image survives a collection while the layer lives"), Image.IsValid()))
    {
        TestTrue(TEXT("The layer still renders into the same image"), Image.Get() == Layer->GetVectorContent().GetTiledImage());
    }
    CheckUniform(*this, TEXT("The collected scene still shows its render"), ReadNode(Layer), Linear(Fill, false), Precision);

    Texture.Reset();
    // The first collection destroys the layer, which releases its content; the next one collects the image.
    CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
    CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
    TestFalse(TEXT("The layer is collected with its texture"), WeakLayer.IsValid());
    TestFalse(TEXT("The image is collected with its layer"), Image.IsValid());
    return true;
}

#endif
