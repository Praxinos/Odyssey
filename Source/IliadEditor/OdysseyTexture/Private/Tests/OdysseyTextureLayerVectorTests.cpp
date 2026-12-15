// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS
#include "Editor.h"
#include "Editor/Transactor.h"
#include "EditorValidatorSubsystem.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "ScopedTransaction.h"
#include "TextureCompiler.h"
#include "TextureResource.h"
#include "UObject/Linker.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UObjectHash.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyRenderContext.h"
#include "OdysseyRenderingAbility.h"
#include "OdysseyRenderingType.h"
#include "OdysseySurfaceTexture2DEditable.h"
#include "OdysseyTextureLayerImageVector.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyTextureTestUtils.h"
#include "OdysseyTiledImage.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorContent.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorLayer.h"
#include "Undo/OdysseyVectorUndoSceneClear.h"

namespace Odyssey::TextureLayerVectorTests
{
namespace TextureTests = Odyssey::TextureTests;
using TextureTests::CheckUniform;
using TextureTests::GetLayerStack;
using TextureTests::ReadTileIds;
using TextureTests::ReadTiledImage;
constexpr int32 Width = 73;
constexpr int32 Height = 67;
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
/** The colors the scene fills the canvas with; asymmetric, so that swapped channels are detected. */
const FColor Fill(200, 40, 120, 255);
const FColor OtherFill(30, 180, 90, 255);
/** The color an uncolored scene is drawn with. */
const FColor Monochrome(160, 160, 160, 255);

/** Creates an opaque 8-bit texture holding a pattern, with its layer stack updated manually. */
UTexture2D* MakeTexture(UObject* Outer, bool bSRGB)
{
    UTexture2D* Texture = NewObject<UTexture2D>(Outer, NAME_None, RF_Public | RF_Transactional);
    FImage Image(Width, Height, ERawImageFormat::BGRA8, bSRGB ? EGammaSpace::sRGB : EGammaSpace::Linear);
    for (int32 Index = 0; Index < Width * Height; ++Index)
    {
        Image.AsBGRA8()[Index] = FColor(uint8(Index % 251), uint8((Index % 7) * 30), 60, 255);
    }
    Texture->Source.Init(Image);
    Texture->SRGB = bSRGB;
    Texture->MipGenSettings = TMGS_NoMipmaps;
    Texture->UpdateResource();
    FTextureCompilingManager::Get().FinishCompilation({ Texture });
    TextureTests::AddLayerStack(Texture);
    return Texture;
}

UOdysseyTextureLayerImageVector* FindVectorLayer(UOdysseyTextureLayerStack* Stack)
{
    for (UOdysseyLayer* Layer : Stack->GetLayers())
    {
        if (UOdysseyTextureLayerImageVector* VectorLayer = Cast<UOdysseyTextureLayerImageVector>(Layer))
        {
            return VectorLayer;
        }
    }
    return nullptr;
}

UOdysseyTextureLayerImageVector* AddVectorLayer(UOdysseyTextureLayerStack* Stack)
{
    return CastChecked<UOdysseyTextureLayerImageVector>(Stack->AddLayer(UOdysseyTextureLayerImageVector::StaticClass()));
}

/**
 * Sets the color of the background of the scene, which fills the canvas when the scene is colored.
 * @param bRedraw False to change the scene without telling the layer, so that only a render of the whole canvas shows the change.
 */
void SetSceneColor(UOdysseyTextureLayerImageVector* Layer, const FColor& Color, bool bRedraw = true)
{
    FOdysseyVectorCell* Cell = Layer->GetVectorCell().Get();
    Cell->GetScene()->GetBackgroundBucket().SetSolidColor(Color.R, Color.G, Color.B, Color.A);
    if (bRedraw)
    {
        Cell->InvalidateRect();
        Cell->GetLayer()->RequestRedraw(Cell, 0);
    }
}

/** Clears the scene as an undoable vector edit, as the clear of a vector cell does. Needs a transaction. */
void ClearScene(UOdysseyTextureLayerImageVector* Layer)
{
    FOdysseyVectorCell* Cell = Layer->GetVectorCell().Get();
    GUndo->StoreUndo(GEditor, MakeUnique<FOdysseyVectorUndoSceneClear>(Cell->GetScene()));
    Cell->SetScene(new FOdysseyVectorGroupPaint(TEXT("Scene")));
    Cell->GetLayer()->RequestRedraw(Cell, 0);
    Cell->GetLayer()->Update(FOdysseyVectorObject::UPDATE_PAINTGROUPS);
}

/** Returns the linear color the layers hold for an 8-bit color of the render: decoded when the texture is sRGB. */
FLinearColor Linear(const FColor& Color, bool bSRGB)
{
    return bSRGB ? FLinearColor::FromSRGBColor(Color) : Color.ReinterpretAsLinear();
}

/** The precision of the tiles: half floats for decoded colors, bytes otherwise. */
float Tolerance(bool bSRGB)
{
    return bSRGB ? 0.002f : 0.5f / 255.0f + 0.0001f;
}

/** Returns the color the layer stack renders for an opaque 8-bit color of the render: the bytes of the texture, as it blends encoded colors by default. */
FLinearColor Stacked(const FColor& Color)
{
    return Color.ReinterpretAsLinear();
}

/** The precision of the stack renders: an sRGB stack decodes its layers into half floats, and encodes them back. */
float StackTolerance(bool bSRGB)
{
    return bSRGB ? 0.003f : 0.5f / 255.0f + 0.0001f;
}

/**
 * Renders the pipeline of a node into a new float render target and reads it back.
 * @param SessionDisplay Shown to render as a view does, showing the active edit sessions.
 */
TArray<FLinearColor> ReadNode(const IOdysseyTextureRenderingAbility* Node, FIntPoint Size = FIntPoint(Width, Height),
    TextureTests::EEditSessionDisplay SessionDisplay = TextureTests::EEditSessionDisplay::Shown)
{
    return TextureTests::ReadRenderPipeline(Node, Size, SessionDisplay);
}

/** Renders the pipeline of a node of the default size as an editor view does: with the display options of the vector layers. */
TArray<FLinearColor> ReadEditorNode(const IOdysseyTextureRenderingAbility* Node)
{
    return TextureTests::ReadRenderPipeline(Node, FIntPoint(Width, Height), TextureTests::EEditSessionDisplay::Shown, EOdysseyRenderingType::Editor);
}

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

/** Renders the layer stack into the texture source and returns its bytes. */
TArray<FColor> ReadTextureBytes(UTexture2D* Texture)
{
    UOdysseyTextureLayerStack* const Stack = GetLayerStack(Texture);
    return TextureTests::ReadTextureBytes(Texture, Stack);
}

bool CheckUniformBytes(FAutomationTestBase& Test, const FString& What, const TArray<FColor>& Bytes, const FColor& Expected)
{
    if (!Test.TestEqual(What + TEXT(": pixel count"), Bytes.Num(), Width * Height))
    {
        return false;
    }
    for (int32 Index = 0; Index < Bytes.Num(); ++Index)
    {
        const FColor& Actual = Bytes[Index];
        if (FMath::Abs(Actual.R - Expected.R) > 1 || FMath::Abs(Actual.G - Expected.G) > 1 || FMath::Abs(Actual.B - Expected.B) > 1 || Actual.A != Expected.A)
        {
            Test.AddError(FString::Printf(TEXT("%s: pixel (%d, %d) expected %s, got %s"), *What, Index % Width, Index / Width,
                *Expected.ToString(), *Actual.ToString()));
            return false;
        }
    }
    return true;
}

/** Sets the sRGB setting of a texture as the details view does, once the build started by the last update of the texture is done. */
void SetSRGB(UTexture2D* Texture, bool bSRGB)
{
    // A build in progress reads the setting: changing it meanwhile breaks the build.
    FTextureCompilingManager::Get().FinishCompilation({ Texture });
    FProperty* Property = FindFProperty<FProperty>(UTexture::StaticClass(), GET_MEMBER_NAME_CHECKED(UTexture, SRGB));
    Texture->PreEditChange(Property);
    Texture->SRGB = bSRGB;
    FPropertyChangedEvent Event(Property);
    Texture->PostEditChangeProperty(Event);
    FTextureCompilingManager::Get().FinishCompilation({ Texture });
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

/** Counts the calls to Modify() on an object: the tiled image calls it before writing tiles. */
struct FModifyCounter
{
    explicit FModifyCounter(UObject* InObject)
        : Object(InObject)
    {
        // Modify() notifies once per object and frame, and the tests run within a frame.
        FCoreUObjectDelegates::ObjectsModifiedThisFrame.Remove(Object);
        Handle = FCoreUObjectDelegates::OnObjectModified.AddLambda([this](UObject* Modified)
        {
            if (Modified == Object)
            {
                ++Count;
                FCoreUObjectDelegates::ObjectsModifiedThisFrame.Remove(Object);
            }
        });
    }

    ~FModifyCounter()
    {
        FCoreUObjectDelegates::OnObjectModified.Remove(Handle);
    }

    UObject* Object;
    int32 Count = 0;
    FDelegateHandle Handle;
};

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

/** Creates the render texture a vector layer saved before the tiled image held its render owned, under its former name. */
UTexture2D* MakeLegacyRenderTexture(UObject* Layer, EObjectFlags ObjectFlags)
{
    UTexture2D* Texture = NewObject<UTexture2D>(Layer, TEXT("Texture"), ObjectFlags);
    FImage Image(4, 4, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
    for (FColor& Pixel : Image.AsBGRA8())
    {
        Pixel = Fill;
    }
    Texture->Source.Init(Image);
    Texture->MipGenSettings = TMGS_NoMipmaps;
    Texture->UpdateResource();
    FTextureCompilingManager::Get().FinishCompilation({ Texture });
    return Texture;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorStackRenderTest, "Odyssey.Texture.Vector.StackRenderAndDuplicate", Odyssey::TextureLayerVectorTests::Flags)

/**
 * A vector layer renders its scene into a transient tiled image when the layer stack is first displayed;
 * a duplicate renders the same pixels from its own scene, into its own image.
 */
bool FOdysseyTextureVectorStackRenderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureLayerVectorTests;
    for (const bool bSRGB : { false, true })
    {
        const FString Encoding = bSRGB ? TEXT("sRGB texture") : TEXT("linear texture");
        TStrongObjectPtr<UTexture2D> Texture(MakeTexture(GetTransientPackage(), bSRGB));
        UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
        UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
        SetSceneColor(Layer, Fill);
        TestNull(Encoding + TEXT(": the scene is not rendered before it is displayed"), Layer->GetVectorContent().GetTiledImage());

        CheckUniform(*this, Encoding + TEXT(": the stack shows the scene of its vector layer"), ReadNode(Stack->GetLayerRoot()), Stacked(Fill), StackTolerance(bSRGB));
        const UOdysseyTiledImage* Image = Layer->GetVectorContent().GetTiledImage();
        if (!TestNotNull(Encoding + TEXT(": the render is held by a tiled image"), Image))
        {
            return false;
        }
        const TArray<FLinearColor> ImagePixels = ReadTiledImage(Image);
        const FLinearColor Expected = Linear(Fill, bSRGB);
        const float Precision = Tolerance(bSRGB);
        CheckUniform(*this, Encoding + TEXT(": the tiles hold the linear colors of the scene"), ImagePixels, Expected, Precision);
        TestEqual(Encoding + TEXT(": the image is not a subobject of the layer"), Image->GetOuter(), static_cast<UObject*>(GetTransientPackage()));
        TestTrue(Encoding + TEXT(": the image is never saved"), Image->HasAnyFlags(RF_Transient));
        TestFalse(Encoding + TEXT(": the tiles are not undoable, an undo redraws the scene"), Image->HasAnyFlags(RF_Transactional));
        TestEqual(Encoding + TEXT(": the tiles hold linear colors"), Image->GetFormat(), bSRGB ? EOdysseyTiledImageFormat::RGBA16F : EOdysseyTiledImageFormat::RGBA8);

        TStrongObjectPtr<UTexture2D> Duplicate(DuplicateObject<UTexture2D>(Texture.Get(), GetTransientPackage()));
        UOdysseyTextureLayerStack* DuplicateStack = GetLayerStack(Duplicate.Get());
        UOdysseyTextureLayerImageVector* DuplicateLayer = FindVectorLayer(DuplicateStack);
        if (!TestNotNull(Encoding + TEXT(": the duplicate has a vector layer"), DuplicateLayer))
        {
            return false;
        }
        TestNull(Encoding + TEXT(": the render is not duplicated"), DuplicateLayer->GetVectorContent().GetTiledImage());
        TestTrue(Encoding + TEXT(": the duplicate has its own scene"), DuplicateLayer->GetVectorCell() != Layer->GetVectorCell());
        CheckUniform(*this, Encoding + TEXT(": the duplicate shows the duplicated scene"), ReadNode(DuplicateStack->GetLayerRoot()), Stacked(Fill), StackTolerance(bSRGB));
        const FOdysseyVectorContent& DuplicateContent = DuplicateLayer->GetVectorContent();
        const UOdysseyTiledImage* DuplicateImage = DuplicateContent.GetTiledImage();
        if (TestNotNull(Encoding + TEXT(": the duplicate renders into a tiled image"), DuplicateImage))
        {
            TestTrue(Encoding + TEXT(": the duplicate renders into its own image"), DuplicateImage != Image);
        }

        // The content of the duplicate follows the scene of the duplicate.
        SetSceneColor(DuplicateLayer, OtherFill);
        CheckUniform(*this, Encoding + TEXT(": the duplicate shows the edits of its scene"), ReadNode(DuplicateStack->GetLayerRoot()), Stacked(OtherFill), StackTolerance(bSRGB));
        CheckUniform(*this, Encoding + TEXT(": the original is not changed by the edits of the duplicate"), ReadNode(Stack->GetLayerRoot()), Stacked(Fill), StackTolerance(bSRGB));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorDrawingFlagsTest, "Odyssey.Texture.Vector.DrawingFlags", Odyssey::TextureLayerVectorTests::Flags)

/**
 * The rendered tiles are kept until the scene asks for a redraw. The scene is changed without telling the layer, so only a new render
 * of the whole canvas shows the change: toggling a display option renders the whole canvas of the editor render, while the final render,
 * which editor renders show without display options, is kept.
 */
bool FOdysseyTextureVectorDrawingFlagsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureLayerVectorTests;
    const float Precision = Tolerance(false);
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(GetTransientPackage(), false));
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
    SetSceneColor(Layer, Fill);
    CheckUniform(*this, TEXT("The colored scene is rendered"), ReadNode(Layer), Linear(Fill, false), Precision);
    const UOdysseyTiledImage* Image = Layer->GetVectorContent().GetTiledImage();
    if (!TestNotNull(TEXT("The render is held by a tiled image"), Image))
    {
        return false;
    }
    FModifyCounter Writes(const_cast<UOdysseyTiledImage*>(Image));

    SetSceneColor(Layer, OtherFill, false);
    CheckUniform(*this, TEXT("Without a redraw request, the tiles are kept"), ReadNode(Layer), Linear(Fill, false), Precision);
    TestEqual(TEXT("Without a redraw request, no tile is written"), Writes.Count, 0);

    Layer->SetIsColored(false);
    const TArray<FLinearColor> Uncolored = ReadEditorNode(Layer);
    const FLinearColor ExpectedMonochrome = Linear(Monochrome, false);
    CheckUniform(*this, TEXT("An uncolored scene is drawn with its monochrome color on the whole canvas"), Uncolored, ExpectedMonochrome, Precision);
    Layer->SetIsColored(true);
    const TArray<FLinearColor> Colored = ReadEditorNode(Layer);
    const FLinearColor ExpectedFill = Linear(Fill, false);
    CheckUniform(*this, TEXT("Without display options, editor renders show the kept tiles of the final render"), Colored, ExpectedFill, Precision);

    Layer->SetIsWireframe(true);
    // The scene has no path: the wireframe draws nothing over the background.
    const TArray<FLinearColor> Wireframe = ReadEditorNode(Layer);
    const FLinearColor ExpectedOtherFill = Linear(OtherFill, false);
    CheckUniform(*this, TEXT("The wireframe toggle renders the editor render on the whole canvas"), Wireframe, ExpectedOtherFill, Precision);
    Layer->SetIsWireframe(false);
    const TArray<FLinearColor> WithoutWireframe = ReadEditorNode(Layer);
    CheckUniform(*this, TEXT("Turning the wireframe off shows the kept tiles of the final render again"), WithoutWireframe, ExpectedFill, Precision);

    // The flags are display options: toggling them within a transaction records nothing to undo.
    const int32 QueueLength = GEditor->Trans->GetQueueLength();
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyTextureLayerVectorTests", "Flags", "Toggle the display options"));
        Layer->SetIsWireframe(true);
        Layer->SetIsColored(false);
    }
    TestEqual(TEXT("Toggling the display options adds nothing to the undo history"), GEditor->Trans->GetQueueLength(), QueueLength);
    TestTrue(TEXT("The wireframe is kept"), Layer->IsWireframe());
    TestFalse(TEXT("The colors are kept off"), Layer->IsColored());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorDisplayOptionsFinalRenderTest, "Odyssey.Texture.Vector.DisplayOptionsKeepFinalRender", Odyssey::TextureLayerVectorTests::Flags)

/**
 * The display options change the editor renders only: while they are toggled and the editor renders are drawn,
 * the final render keeps showing the scene in its colors and none of its tiles is written.
 */
bool FOdysseyTextureVectorDisplayOptionsFinalRenderTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureLayerVectorTests;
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
    FOdysseyVectorContent& Content = Layer->GetVectorContent();
    UOdysseyTiledImage* const Image = Content.GetTiledImage();
    if (!TestNotNull(TEXT("The final render is held by a tiled image"), Image))
    {
        return false;
    }
    FModifyCounter Writes(Image);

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
    TestEqual(TEXT("Toggling the display options writes no tile of the final render"), Writes.Count, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorCanvasResizeTest, "Odyssey.Texture.Vector.CanvasResize", Odyssey::TextureLayerVectorTests::Flags)

/** When the texture changes size, the vector layer renders its scene again on the whole new canvas, and drops the tiles of the former one. */
bool FOdysseyTextureVectorCanvasResizeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureLayerVectorTests;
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
    TestTrue(TEXT("The tiles cover the canvas"), Image->GetTileBounds() == FIntRect(0, 0, 128, 128));

    // Wider and shorter: pixels beyond the former width, and fewer tile rows.
    const FIntPoint NewSize(101, 45);
    Texture->Source.Init(NewSize.X, NewSize.Y, 1, 1, TSF_BGRA8);
    CheckUniform(*this, TEXT("The scene is rendered on the whole resized canvas"), ReadNode(Layer, NewSize), Linear(Fill, false), Precision, NewSize);
    TestTrue(FString::Printf(TEXT("The tiles of the former canvas are dropped, got %s"), *Image->GetTileBounds().ToString()),
        Image->GetTileBounds() == FIntRect(0, 0, 128, 64));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorSRGBChangeTest, "Odyssey.Texture.Vector.SRGBChangeKeepsBytes", Odyssey::TextureLayerVectorTests::Flags)

/** Changing the sRGB setting of a texture keeps the bytes of the render of its vector layers: their tiles follow the new encoding. */
bool FOdysseyTextureVectorSRGBChangeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureLayerVectorTests;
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

    SetSRGB(Texture.Get(), false);
    CheckUniformBytes(*this, TEXT("Bytes are kept when sRGB is turned off"), ReadTextureBytes(Texture.Get()), Fill);
    TestEqual(TEXT("The render of a linear texture holds its bytes"), Layer->GetVectorContent().GetTiledImage()->GetFormat(), EOdysseyTiledImageFormat::RGBA8);

    SetSRGB(Texture.Get(), true);
    CheckUniformBytes(*this, TEXT("Bytes are kept when sRGB is turned on"), ReadTextureBytes(Texture.Get()), Fill);
    TestEqual(TEXT("The render is decoded again"), Layer->GetVectorContent().GetTiledImage()->GetFormat(), EOdysseyTiledImageFormat::RGBA16F);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorInteractiveTest, "Odyssey.Texture.Vector.InteractiveRedraws", Odyssey::TextureLayerVectorTests::Flags)

/**
 * Interactive redraws of the scene are shown by the views through one edit session, without writing tiles nor creating render targets.
 * The final redraw ends the session; the areas it showed and the final area are rendered into the tiles once, when displayed.
 */
bool FOdysseyTextureVectorInteractiveTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureLayerVectorTests;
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
    const TMap<FIntPoint, FOdysseyTileId> TilesBefore = ReadTileIds(*this, Image);
    FModifyCounter Writes(const_cast<UOdysseyTiledImage*>(Image));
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
    TestEqual(TEXT("No tile is written during the interaction"), Writes.Count, 0);
    TestTrue(TEXT("The tiles are unchanged during the interaction"), ReadTileIds(*this, Image).OrderIndependentCompareEqual(TilesBefore));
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
    TestEqual(TEXT("The tiles are rendered when displayed"), Writes.Count, 0);

    const TArray<FLinearColor> Committed = ReadNode(Layer, FIntPoint(Width, Height), TextureTests::EEditSessionDisplay::Hidden);
    TestEqual(TEXT("The tiles are written once"), Writes.Count, 1);
    CheckPixel(*this, TEXT("The tiles hold the areas shown by the session"), Committed, FIntPoint(14, 15), Linear(OtherFill, false), Precision);
    CheckPixel(*this, TEXT("The tiles hold the area of the final redraw"), Committed, FIntPoint(52, 42), Linear(OtherFill, false), Precision);
    CheckPixel(*this, TEXT("The tiles keep the areas no redraw asked for"), Committed, FIntPoint(2, 60), Linear(Fill, false), Precision);
    ReadNode(Layer);
    TestEqual(TEXT("Displaying again writes no tile"), Writes.Count, 1);

    CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
    TestFalse(TEXT("The render target of the ended session is released"), WeakTarget.IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorUndoTest, "Odyssey.Texture.Vector.Undo", Odyssey::TextureLayerVectorTests::Flags)

/**
 * Undoing a vector edit shows the previous render, whether the edit was displayed after its transaction,
 * or within it. The tiles are not recorded in the transaction: the undo redraws the scene.
 */
bool FOdysseyTextureVectorUndoTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureLayerVectorTests;
    const float Precision = Tolerance(false);
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(GetTransientPackage(), false));
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
    SetSceneColor(Layer, Fill);
    CheckUniform(*this, TEXT("The scene is rendered"), ReadNode(Layer), Linear(Fill, false), Precision);

    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyTextureLayerVectorTests", "Clear", "Clear the scene"));
        ClearScene(Layer);
    }
    CheckUniform(*this, TEXT("The cleared scene renders nothing"), ReadNode(Layer), FLinearColor::Transparent, Precision);
    TestTrue(TEXT("Undo the clear"), GEditor->UndoTransaction());
    CheckUniform(*this, TEXT("The undone clear shows the previous render"), ReadNode(Layer), Linear(Fill, false), Precision);
    TestTrue(TEXT("Redo the clear"), GEditor->RedoTransaction());
    CheckUniform(*this, TEXT("The redone clear renders nothing"), ReadNode(Layer), FLinearColor::Transparent, Precision);
    TestTrue(TEXT("Undo the clear again"), GEditor->UndoTransaction());
    CheckUniform(*this, TEXT("The clear undone again shows the previous render"), ReadNode(Layer), Linear(Fill, false), Precision);

    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyTextureLayerVectorTests", "ClearDisplayed", "Clear and display the scene"));
        ClearScene(Layer);
        CheckUniform(*this, TEXT("The clear displayed within its transaction renders nothing"), ReadNode(Layer), FLinearColor::Transparent, Precision);
    }
    const FTransaction* Displayed = GEditor->Trans->GetTransaction(GEditor->Trans->GetQueueLength() - 1);
    if (TestNotNull(TEXT("The displayed clear is in the undo history"), Displayed))
    {
        TestFalse(TEXT("The transaction does not record the tiles"), Displayed->ContainsObject(Layer->GetVectorContent().GetTiledImage()));
    }
    TestTrue(TEXT("Undo the displayed clear"), GEditor->UndoTransaction());
    CheckUniform(*this, TEXT("The undone displayed clear shows the previous render"), ReadNode(Layer), Linear(Fill, false), Precision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorGarbageCollectionTest, "Odyssey.Texture.Vector.GarbageCollection", Odyssey::TextureLayerVectorTests::Flags)

/**
 * The vector content keeps its image alive while the layer lives, and does not keep the layer alive: both are collected with the texture.
 */
bool FOdysseyTextureVectorGarbageCollectionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureLayerVectorTests;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorPersistenceTest, "Odyssey.Texture.Vector.Persistence", Odyssey::TextureLayerVectorTests::Flags)

/**
 * The render of a vector layer is not saved: a loaded layer renders its scene when displayed, without dirtying its package.
 * The render texture of a layer saved before the tiled image held the render still loads, and is no longer saved.
 */
bool FOdysseyTextureVectorPersistenceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureLayerVectorTests;
    // This temporary fixture tests persistence, not project asset validation.
    FScopedDisableValidateOnSave DisableValidation;
    const float Precision = StackTolerance(true);
    TextureTests::FTemporaryPackageFile File(TEXT("/OdysseyTextureVectorTests/"));

    UPackage* Package = File.CreatePackage();
    TStrongObjectPtr<UTexture2D> Texture(MakeTexture(Package, true));
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
    SetSceneColor(Layer, Fill);
    const TArray<FLinearColor> Reference = ReadNode(Stack->GetLayerRoot());
    CheckUniform(*this, TEXT("The scene is rendered before saving"), Reference, Stacked(Fill), Precision);
    // Public, so that the save writes it as the former render texture was: referenced by a property that no longer exists.
    // Remove the former render texture part when no shipped content holds legacy vector render textures any more.
    MakeLegacyRenderTexture(Layer, RF_Public);
    const FString AssetName = Texture->GetName();
    const bool bSaved = File.Save(Package, Texture.Get());
    if (!TestTrue(TEXT("Save the texture"), bSaved))
    {
        return false;
    }
    // Keep the original alive under another name to force a real disk load.
    UPackage* LoadedPackage = File.LoadFromDisk(Package, TEXT("_Original"));
    UTexture2D* LoadedTexture = LoadedPackage ? FindObject<UTexture2D>(LoadedPackage, *AssetName) : nullptr;
    if (!TestNotNull(TEXT("Load the texture"), LoadedTexture))
    {
        return false;
    }
    UOdysseyTextureLayerStack* LoadedStack = GetLayerStack(LoadedTexture);
    UOdysseyTextureLayerImageVector* LoadedLayer = FindVectorLayer(LoadedStack);
    if (!TestNotNull(TEXT("Load the vector layer"), LoadedLayer))
    {
        return false;
    }
    UTexture2D* LoadedLegacyTexture = FindObject<UTexture2D>(LoadedLayer, TEXT("Texture"));
    TestNotNull(TEXT("The former render texture is loaded with the layer"), LoadedLegacyTexture);
    TestNull(TEXT("The render is not saved"), LoadedLayer->GetVectorContent().GetTiledImage());
    TestFalse(TEXT("Loading does not dirty the package"), LoadedPackage->IsDirty());

    CheckUniform(*this, TEXT("The loaded layer renders its scene"), ReadNode(LoadedStack->GetLayerRoot()), Stacked(Fill), Precision);
    TestNotNull(TEXT("The loaded layer renders into a tiled image"), LoadedLayer->GetVectorContent().GetTiledImage());
    TestFalse(TEXT("Displaying the loaded vector layer does not dirty its package"), LoadedPackage->IsDirty());
    // Check that this package can be dirtied, so that the check above is meaningful.
    LoadedLayer->Modify();
    TestTrue(TEXT("Editing the loaded layer dirties its package"), LoadedPackage->IsDirty());
    LoadedPackage->SetDirtyFlag(false);

    // Once loaded, nothing references the former render texture: the next save drops it.
    if (LoadedLegacyTexture)
    {
        LoadedLegacyTexture->ClearFlags(RF_Public);
    }

    const bool bResaved = File.Save(LoadedPackage, LoadedTexture);
    if (!TestTrue(TEXT("Save the loaded texture"), bResaved))
    {
        return false;
    }
    UPackage* ReloadedPackage = File.LoadFromDisk(LoadedPackage, TEXT("_Loaded"));
    UTexture2D* ReloadedTexture = ReloadedPackage ? FindObject<UTexture2D>(ReloadedPackage, *AssetName) : nullptr;
    if (!TestNotNull(TEXT("Reload the texture"), ReloadedTexture))
    {
        return false;
    }
    UOdysseyTextureLayerStack* ReloadedStack = GetLayerStack(ReloadedTexture);
    UOdysseyTextureLayerImageVector* ReloadedLayer = FindVectorLayer(ReloadedStack);
    if (!TestNotNull(TEXT("Reload the vector layer"), ReloadedLayer))
    {
        return false;
    }
    TestNull(TEXT("The former render texture is not saved again"), FindObject<UTexture2D>(ReloadedLayer, TEXT("Texture")));
    CheckUniform(*this, TEXT("The resaved layer renders its scene"), ReadNode(ReloadedStack->GetLayerRoot()), Stacked(Fill), Precision);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorReloadBytesTest, "Odyssey.Texture.Vector.ReloadWritesRenderBytes", Odyssey::TextureLayerVectorTests::Flags)

/**
 * A vector layer loaded from disk writes the bytes of its render into the texture, as a new one does, whether the texture
 * is sRGB or linear: a reloaded vector layer is not shown brighter nor darker.
 */
bool FOdysseyTextureVectorReloadBytesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureLayerVectorTests;
    // This temporary fixture tests persistence, not project asset validation.
    FScopedDisableValidateOnSave DisableValidation;
    for (const bool bSRGB : { true, false })
    {
        FString Encoding;
        if (bSRGB)
        {
            Encoding = TEXT("sRGB texture");
        }
        else
        {
            Encoding = TEXT("linear texture");
        }

        TextureTests::FTemporaryPackageFile File(TEXT("/OdysseyTextureVectorTests/"));
        UPackage* Package = File.CreatePackage();
        UTexture2D* const NewTexture = MakeTexture(Package, bSRGB);
        TStrongObjectPtr<UTexture2D> Texture(NewTexture);
        UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
        UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
        SetSceneColor(Layer, Fill);
        const FString AssetName = Texture->GetName();
        const bool bSaved = File.Save(Package, Texture.Get());
        if (!TestTrue(Encoding + TEXT(": save the texture"), bSaved))
        {
            return false;
        }
        // Keep the original alive under another name to force a real disk load.
        UPackage* LoadedPackage = File.LoadFromDisk(Package, TEXT("_Original"));
        UTexture2D* LoadedTexture = nullptr;
        if (LoadedPackage)
        {
            LoadedTexture = FindObject<UTexture2D>(LoadedPackage, *AssetName);
        }

        if (!TestNotNull(Encoding + TEXT(": load the texture"), LoadedTexture))
        {
            return false;
        }

        UOdysseyTextureLayerStack* LoadedStack = GetLayerStack(LoadedTexture);
        UOdysseyTextureLayerImageVector* LoadedLayer = FindVectorLayer(LoadedStack);
        if (!TestNotNull(Encoding + TEXT(": load the vector layer"), LoadedLayer))
        {
            return false;
        }

        const TArray<FColor> LoadedBytes = ReadTextureBytes(LoadedTexture);
        CheckUniformBytes(*this, Encoding + TEXT(": a reloaded vector layer writes the bytes of its render"), LoadedBytes, Fill);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorDisplayOptionsSourceTest, "Odyssey.Texture.Vector.DisplayOptionsStayOutOfSource", Odyssey::TextureLayerVectorTests::Flags)

/**
 * While the texture is edited with the colors of a vector layer off, its displayed pixels show the scene in its monochrome color,
 * whereas its source, written when it is saved, shows the scene in its colors; the save keeps the displayed pixels.
 */
bool FOdysseyTextureVectorDisplayOptionsSourceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureLayerVectorTests;
    // This temporary fixture tests the saved source, not project asset validation.
    FScopedDisableValidateOnSave DisableValidation;
    TextureTests::FTemporaryPackageFile File(TEXT("/OdysseyTextureVectorTests/"));
    UPackage* const Package = File.CreatePackage();
    UTexture2D* const NewTexture = MakeTexture(Package, false);
    TStrongObjectPtr<UTexture2D> Texture(NewTexture);
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture.Get());
    UOdysseyTextureLayerImageVector* Layer = AddVectorLayer(Stack);
    Stack->SetTextureUpdateMode(EOdysseyTextureLayerStackTextureUpdateMode::Instantaneous);
    Stack->ActivateTextureFastUpdate();
    ON_SCOPE_EXIT { Stack->InactivateTextureFastUpdate(); };
    // Edited once the edition started: only the save writes the scene into the source.
    SetSceneColor(Layer, Fill);
    Layer->SetIsColored(false);

    // The vector layer, opaque on the whole canvas, hides the pattern of the texture.
    Stack->UpdateTexture(true);
    const TSharedPtr<FOdysseySurfaceTexture2DEditable> Surface = Stack->GetSurface();
    if (!TestTrue(TEXT("The edited texture has a surface"), Surface.IsValid()))
    {
        return false;
    }
    const TSharedPtr<::ULIS::FBlock> Block = Surface->Block();
    auto ReadDisplayedBytes = [&Block]() -> TArray<FColor>
    {
        TArray<FColor> Displayed;
        Displayed.Reserve(Width * Height);
        for (int32 PixelY = 0; PixelY < Height; ++PixelY)
        {
            for (int32 PixelX = 0; PixelX < Width; ++PixelX)
            {
                // The surface of a BGRA8 texture holds its bytes.
                const uint8* const Pixel = Block->PixelBits(static_cast<uint16>(PixelX), static_cast<uint16>(PixelY));
                Displayed.Add(FColor(Pixel[2], Pixel[1], Pixel[0], Pixel[3]));
            }
        }
        return Displayed;
    };
    const TArray<FColor> Displayed = ReadDisplayedBytes();
    CheckUniformBytes(*this, TEXT("The displayed texture shows the scene without its colors"), Displayed, Monochrome);

    FImage EditedSource;
    const bool bReadEdited = Texture->Source.GetMipImage(EditedSource, 0);
    if (!TestTrue(TEXT("Read the source of the edited texture"), bReadEdited))
    {
        return false;
    }
    const TArrayView64<FColor> EditedBytes = EditedSource.AsBGRA8();
    TestNotEqual(TEXT("Before the save, the source does not hold the scene"), EditedBytes[0], Fill);

    const bool bSaved = File.Save(Package, Texture.Get());
    if (!TestTrue(TEXT("Save the texture"), bSaved))
    {
        return false;
    }
    FImage Image;
    const bool bRead = Texture->Source.GetMipImage(Image, 0);
    if (!TestTrue(TEXT("Read the source of the texture"), bRead))
    {
        return false;
    }
    const TArrayView64<FColor> SourceBytes = Image.AsBGRA8();
    const TArray<FColor> Bytes(SourceBytes.GetData(), SourceBytes.Num());
    CheckUniformBytes(*this, TEXT("A save writes the scene in its colors into the texture source"), Bytes, Fill);
    const TArray<FColor> DisplayedAfterSave = ReadDisplayedBytes();
    CheckUniformBytes(*this, TEXT("The displayed texture still shows the scene without its colors after the save"), DisplayedAfterSave, Monochrome);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyTextureVectorLegacyAssetTest, "Odyssey.Texture.Vector.LegacyAsset", Odyssey::TextureLayerVectorTests::Flags)

/**
 * A texture saved with a vector layer by a former version, with its former properties, loads and renders its scene, without
 * dirtying its package.
 */
bool FOdysseyTextureVectorLegacyAssetTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::TextureLayerVectorTests;
    // TODO: load a dedicated read-only copy of the fixture under a test content folder: the shipped brush stops being legacy once resaved.
    const FString PackageName = TEXT("/Odyssey/Brushes/Vector_Tools/V_Pencil_0");

    // The fixture must still be in the former format: its vector layer holds the former property mVectorBlockId, which no class
    // declares any more and which the next save drops. Fail loudly rather than test an asset that is no longer legacy.
    FString Filename;
    const FString& AssetExtension = FPackageName::GetAssetPackageExtension();
    const bool bFound = FPackageName::TryConvertLongPackageNameToFilename(PackageName, Filename, AssetExtension);
    if (!TestTrue(TEXT("Find the file of the legacy fixture"), bFound))
    {
        return false;
    }
    TArray<uint8> FileBytes;
    const bool bRead = FFileHelper::LoadFileToArray(FileBytes, *Filename);
    if (!TestTrue(TEXT("Read the file of the legacy fixture"), bRead))
    {
        return false;
    }
    const FAnsiStringView FormerProperty("mVectorBlockId");
    bool bHoldsFormerProperty = false;
    for (int32 Index = 0; Index + FormerProperty.Len() <= FileBytes.Num() && !bHoldsFormerProperty; ++Index)
    {
        bHoldsFormerProperty = FMemory::Memcmp(FileBytes.GetData() + Index, FormerProperty.GetData(), FormerProperty.Len()) == 0;
    }

    if (!TestTrue(TEXT("The fixture is still saved by a former version, with the former property mVectorBlockId: restore a legacy copy if it was resaved"), bHoldsFormerProperty))
    {
        return false;
    }

    // Only a fresh load runs the migration of the former properties: record whether the editor already loaded the fixture.
    const bool bAlreadyLoaded = FindPackage(nullptr, *PackageName) != nullptr;
    const FString ObjectPath = PackageName + TEXT(".V_Pencil_0");
    UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *ObjectPath);
    if (!TestNotNull(TEXT("Load the texture saved by a former version"), Texture))
    {
        return false;
    }

    if (bAlreadyLoaded)
    {
        AddWarning(TEXT("SKIPPED: the load-dirty check, the legacy fixture was already loaded"));
    }
    else
    {
        TestFalse(TEXT("Loading the legacy asset does not dirty its package"), Texture->GetPackage()->IsDirty());
    }
    UOdysseyTextureLayerStack* Stack = GetLayerStack(Texture);
    UOdysseyTextureLayerImageVector* Layer = FindVectorLayer(Stack);
    if (!TestNotNull(TEXT("The texture has a vector layer"), Layer))
    {
        return false;
    }

    // Display from a clean package, whatever the editor did with it before, then give the package its state back.
    UPackage* Package = Texture->GetPackage();
    const bool bWasDirty = Package->IsDirty();
    Package->SetDirtyFlag(false);
    ON_SCOPE_EXIT
    {
        Package->SetDirtyFlag(bWasDirty);
    };

    const FIntPoint Size(Texture->Source.GetSizeX(), Texture->Source.GetSizeY());
    UOdysseyLayer* const LayerRoot = Stack->GetLayerRoot();
    const TArray<FLinearColor> Pixels = ReadNode(LayerRoot, Size, TextureTests::EEditSessionDisplay::Hidden);
    TestNotNull(TEXT("The vector layer renders into a tiled image"), Layer->GetVectorContent().GetTiledImage());
    TestFalse(TEXT("Displaying the vector layer does not dirty its package"), Package->IsDirty());
    if (!TestEqual(TEXT("The layer stack renders the canvas"), Pixels.Num(), Size.X * Size.Y))
    {
        return false;
    }

    // TODO: compare with an expected image of a dedicated legacy fixture. The source of the shipped brush is not one: it does not
    // hold the render of its vector layer. Until then, the migrated layer is only checked to render its scene.
    int32 Drawn = 0;
    for (const FLinearColor& Pixel : Pixels)
    {
        if (Pixel.A > 0.0f)
        {
            ++Drawn;
        }
    }
    TestTrue(TEXT("The migrated vector layer renders its scene"), Drawn > 0);
    return true;
}

#endif
