// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "OdysseyRasterEditSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Editor.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Logging/StructuredLog.h"
#include "Math/TranslationMatrix.h"
#include "Misc/AutomationTest.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "ScopedTransaction.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectIterator.h"

#include "OdysseyRenderContext.h"
#include "OdysseyTiledImage.h"
#include "OdysseyTiledImageBlock.h"
#include "Tests/OdysseyImagingTestUtils.h"

namespace Odyssey::RasterEditSessionTests
{
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
constexpr int32 TestSize = 80;

/** An image of opaque pixels whose color depends on their position, spanning 2x2 tiles of 64 pixels. */
TStrongObjectPtr<UOdysseyTiledImage> MakeImage()
{
    TStrongObjectPtr<UOdysseyTiledImage> Image(NewObject<UOdysseyTiledImage>(GetTransientPackage(), NAME_None, RF_Transactional));
    Image->Initialize(64, EOdysseyTiledImageFormat::RGBA32F);
    ::ULIS::FBlock Block(TestSize, TestSize, ::ULIS::Format_RGBAF);
    for (int32 Y = 0; Y < TestSize; ++Y)
    {
        for (int32 X = 0; X < TestSize; ++X)
        {
            float* Pixel = reinterpret_cast<float*>(Block.PixelBits(static_cast<uint16>(X), static_cast<uint16>(Y)));
            Pixel[0] = X / float(TestSize);
            Pixel[1] = Y / float(TestSize);
            Pixel[2] = 0.5f;
            Pixel[3] = 1.0f;
        }
    }
    Odyssey::TiledImage::CopyFromBlock(*Image, Block, FIntRect(0, 0, TestSize, TestSize), FIntPoint::ZeroValue);
    return Image;
}

/** Reads a render target as linear colors; empty, with the reason logged, when it cannot be read. */
TArray<FLinearColor> ReadTarget(UTextureRenderTarget2D* Target)
{
    if (!Target)
    {
        UE_LOGFMT(LogTemp, Error, "Cannot read a null render target.");
        return {};
    }
    return Odyssey::ImagingTests::ReadLinearPixels(Target);
}

TArray<FLinearColor> ReadImage(const UOdysseyTiledImage& Image)
{
    TStrongObjectPtr<UTextureRenderTarget2D> Target(Image.CreateRenderTarget(FIntPoint(TestSize, TestSize)));
    Image.Render(Target.Get(), FIntRect(0, 0, TestSize, TestSize), FIntPoint::ZeroValue);
    return ReadTarget(Target.Get());
}

/** Renders an area of a content replacement into a new float target of its destination size. */
TArray<FLinearColor> ReadReplacement(const IOdysseyTextureRenderingAbility::FRenderFunction& Draw, const FIntRect& SourceRect,
    const FIntRect& DestinationRect, const FMatrix& Transform)
{
    const TStrongObjectPtr<UTextureRenderTarget2D> Target = Odyssey::ImagingTests::CreateFloatTarget(DestinationRect.Max);
    ENQUEUE_RENDER_COMMAND(OdysseyRasterEditSessionTestRenderArea)(
        [Target = Target.Get(), Draw, SourceRect, DestinationRect, Transform](FRHICommandListImmediate& RHICmdList)
        {
            FRDGBuilder Graph(RHICmdList);
            FRDGTextureRef Destination = Target->GetRenderTargetResource()->GetRenderTargetTexture(Graph);
            Draw(Graph, GMaxRHIShaderPlatform, Destination, SourceRect, DestinationRect, Transform);
            Graph.Execute();
        });
    return ReadTarget(Target.Get());
}

/** Renders a content replacement into a new float target. */
TArray<FLinearColor> ReadReplacement(const IOdysseyTextureRenderingAbility::FRenderFunction& Draw)
{
    const TStrongObjectPtr<UTextureRenderTarget2D> Target = Odyssey::ImagingTests::CreateFloatTarget(FIntPoint(TestSize, TestSize));
    ENQUEUE_RENDER_COMMAND(OdysseyRasterEditSessionTestRender)(
        [Target = Target.Get(), Draw](FRHICommandListImmediate& RHICmdList)
        {
            FRDGBuilder Graph(RHICmdList);
            FRDGTextureRef Destination = Target->GetRenderTargetResource()->GetRenderTargetTexture(Graph);
            Draw(Graph, GMaxRHIShaderPlatform, Destination, FIntRect(0, 0, TestSize, TestSize), FIntRect(0, 0, TestSize, TestSize), FMatrix::Identity);
            Graph.Execute();
        });
    return ReadTarget(Target.Get());
}

bool ComparePixels(FAutomationTestBase& Test, const TCHAR* What, const TArray<FLinearColor>& Expected, const TArray<FLinearColor>& Actual)
{
    if (!Test.TestEqual(FString::Printf(TEXT("%s: pixel count"), What), Actual.Num(), Expected.Num()) || Actual.IsEmpty())
    {
        return false;
    }
    for (int32 Index = 0; Index < Expected.Num(); ++Index)
    {
        if (!Actual[Index].Equals(Expected[Index], 0.0001f))
        {
            Test.AddError(FString::Printf(TEXT("%s: pixel (%d, %d) expected %s, got %s"), What, Index % TestSize, Index / TestSize,
                *Expected[Index].ToString(), *Actual[Index].ToString()));
            return false;
        }
    }
    return true;
}

/** Returns the tile ids of an image, read from its private Tiles property; empty, with the reason logged, without the property. */
TMap<FIntPoint, FOdysseyTileId> ReadTileIds(const UOdysseyTiledImage& Image)
{
    const UClass* const ImageClass = Image.GetClass();
    const FMapProperty* Property = FindFProperty<FMapProperty>(ImageClass, TEXT("Tiles"));
    if (!Property)
    {
        UE_LOGF(LogTemp, Error, "%ls has no Tiles property to read the tile ids from.", *ImageClass->GetName());
        return {};
    }
    return *Property->ContainerPtrToValuePtr<TMap<FIntPoint, FOdysseyTileId>>(&Image);
}

/** Clears an area of the session target, as a tool would draw into it. */
void ClearTarget(FOdysseyRasterEditSession& Session, const FIntRect& Rect)
{
    ::ULIS::FBlock Transparent(TestSize, TestSize, ::ULIS::Format_RGBAF);
    FMemory::Memzero(Transparent.Bits(), Transparent.BytesTotal());
    Odyssey::TiledImage::CopyBlockToRenderTarget(*Session.GetTarget(), EOdysseyTiledImageFormat::RGBA32F, Transparent, { Rect });
    Session.Invalidate({ Rect });
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionPreviewTest, "Odyssey.Imaging.RasterEditSession.Preview", Odyssey::RasterEditSessionTests::TestFlags)
/** A session starts from the tiles, is shown by the views through their context, and discards its edits when it ends. */
bool FOdysseyRasterEditSessionPreviewTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeImage();
    const TArray<FLinearColor> Original = ReadImage(*Image);
    const TMap<FIntPoint, FOdysseyTileId> OriginalTiles = ReadTileIds(*Image);
    const FGuid Id = FGuid::NewGuid();

    TSharedRef<FOdysseyRenderPreview> RenderPreview = MakeShared<FOdysseyRenderPreview>();
    TArray<FIntRect> PreviewInvalidations;
    RenderPreview->OnInvalidated().AddLambda([&PreviewInvalidations](const TArray<FIntRect>& Rects) { PreviewInvalidations.Append(Rects); });
    FOdysseyRasterEditPreview Preview(RenderPreview);

    TestFalse(TEXT("No session without size"), FOdysseyRasterEditSession::Begin(Id, *Image, FIntPoint::ZeroValue).IsValid());
    TSharedPtr<FOdysseyRasterEditSession> Session = FOdysseyRasterEditSession::Begin(Id, *Image, FIntPoint(TestSize, TestSize));
    if (!TestTrue(TEXT("Begin a session"), Session.IsValid()))
    {
        return false;
    }

    if (!TestTrue(TEXT("A new session is active"), Session->IsActive()))
    {
        return false;
    }
    ComparePixels(*this, TEXT("The target starts with the tiles"), Original, ReadTarget(Session->GetTarget()));
    const FOdysseyRenderOverride* Override = RenderPreview->GetContext().Overrides.Find(Id);
    if (!TestNotNull(TEXT("The preview overrides the edited content"), Override))
    {
        return false;
    }

    if (!TestTrue(TEXT("The preview replaces the edited content"), bool(Override->ContentReplacement)))
    {
        return false;
    }
    TestTrue(TEXT("Beginning a session renders nothing again"), PreviewInvalidations.IsEmpty());

    const FIntRect Erased(10, 10, 20, 20);
    ClearTarget(*Session, Erased);
    TestTrue(TEXT("Edits invalidate the view"), PreviewInvalidations.Contains(Erased));
    const TArray<FLinearColor> Edited = ReadReplacement(RenderPreview->GetContext().Overrides.FindChecked(Id).ContentReplacement);
    const int32 EditedIndex = 15 * TestSize + 15;
    if (TestTrue(TEXT("The replacement is read"), Edited.IsValidIndex(EditedIndex)))
    {
        TestTrue(TEXT("The replacement shows the edit"), Edited[EditedIndex].Equals(FLinearColor::Transparent));
    }
    ComparePixels(*this, TEXT("The tiles are not edited"), Original, ReadImage(*Image));

    // Beginning another session of the same content ends the first one.
    TSharedPtr<FOdysseyRasterEditSession> Second = FOdysseyRasterEditSession::Begin(Id, *Image, FIntPoint(TestSize, TestSize));
    TestFalse(TEXT("A content has a single session"), Session->IsActive());
    PreviewInvalidations.Reset();
    ClearTarget(*Second, Erased);
    const TWeakObjectPtr<UTextureRenderTarget2D> SecondTarget = Second->GetTarget();
    Second->End();
    const bool bTargetReleased = !SecondTarget.IsValid() || !SecondTarget->GetResource();
    TestTrue(TEXT("Ending a session releases its render target"), bTargetReleased);
    TestTrue(TEXT("Ending a session removes its replacement"), RenderPreview->GetContext().Overrides.IsEmpty());
    TestTrue(TEXT("Ending a session renders its edits again"), PreviewInvalidations.Contains(Erased));
    TestTrue(TEXT("Ending a session leaves the tiles"), ReadTileIds(*Image).OrderIndependentCompareEqual(OriginalTiles));
    TestFalse(TEXT("An ended session cannot be committed"), Second->Commit({ Erased }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionCommitTest, "Odyssey.Imaging.RasterEditSession.Commit", Odyssey::RasterEditSessionTests::TestFlags)
/** A commit writes the touched tiles only, as one undoable change. */
bool FOdysseyRasterEditSessionCommitTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeImage();
    const TArray<FLinearColor> Original = ReadImage(*Image);
    const TMap<FIntPoint, FOdysseyTileId> Before = ReadTileIds(*Image);
    TSharedPtr<FOdysseyRasterEditSession> Session = FOdysseyRasterEditSession::Begin(FGuid::NewGuid(), *Image, FIntPoint(TestSize, TestSize));
    if (!TestTrue(TEXT("Begin a session"), Session.IsValid()))
    {
        return false;
    }
    const FIntRect Erased(10, 10, 20, 20);
    ClearTarget(*Session, Erased);
    const TArray<FLinearColor> Edited = ReadTarget(Session->GetTarget());
    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyRasterEditSessionTests", "Commit", "Commit edit session"));
        TestTrue(TEXT("Commit the session"), Session->Commit({ Erased }));
    }
    TestFalse(TEXT("A commit ends the session"), Session->IsActive());
    ComparePixels(*this, TEXT("The tiles hold the edit"), Edited, ReadImage(*Image));

    const TMap<FIntPoint, FOdysseyTileId> After = ReadTileIds(*Image);
    int32 Changed = 0;
    for (const TPair<FIntPoint, FOdysseyTileId>& Pair : Before)
    {
        const FOdysseyTileId* AfterId = After.Find(Pair.Key);
        Changed += !AfterId || !(*AfterId == Pair.Value);
    }
    TestEqual(TEXT("The commit replaces the touched tile only"), Changed, 1);

    TestTrue(TEXT("Undo the commit"), GEditor->UndoTransaction());
    TestTrue(TEXT("Undo restores the tiles"), ReadTileIds(*Image).OrderIndependentCompareEqual(Before));
    ComparePixels(*this, TEXT("Undone commit"), Original, ReadImage(*Image));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionEditedTilesTest, "Odyssey.Imaging.RasterEditSession.EditedTiles", Odyssey::RasterEditSessionTests::TestFlags)
/** A session remembers the tiles its edits invalidate, clipped to the target, and Commit() writes those tiles only. */
bool FOdysseyRasterEditSessionEditedTilesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeImage();
    const TMap<FIntPoint, FOdysseyTileId> Before = ReadTileIds(*Image);
    TSharedPtr<FOdysseyRasterEditSession> Session = FOdysseyRasterEditSession::Begin(FGuid::NewGuid(), *Image, FIntPoint(TestSize, TestSize));
    if (!TestTrue(TEXT("Begin a session"), Session.IsValid()))
    {
        return false;
    }

    const TArray<FIntRect> InitialRects = Session->GetEditedRects();
    TestTrue(TEXT("A new session has no edited tile"), InitialRects.IsEmpty());
    // The first tile, and the last tile, which the edge of the target clips.
    const FIntRect FirstErased(10, 10, 20, 20);
    const FIntRect LastErased(70, 70, 75, 75);
    ClearTarget(*Session, FirstErased);
    ClearTarget(*Session, LastErased);
    const int32 TileSize = static_cast<int32>(Image->GetTileSize());
    const TArray<FIntRect> Expected = { FIntRect(0, 0, TileSize, TileSize), FIntRect(TileSize, TileSize, TestSize, TestSize) };
    const TArray<FIntRect> EditedRects = Session->GetEditedRects();
    TestEqual(TEXT("The session remembers one rect per edited tile"), EditedRects.Num(), Expected.Num());
    TestTrue(TEXT("The session remembers the whole first tile"), EditedRects.Contains(Expected[0]));
    TestTrue(TEXT("The session remembers the last tile, clipped to the target"), EditedRects.Contains(Expected[1]));

    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyRasterEditSessionTests", "CommitEditedTiles", "Commit edited tiles"));
        const bool bCommitted = Session->Commit();
        TestTrue(TEXT("Commit the edited tiles"), bCommitted);
    }
    const bool bStillActive = Session->IsActive();
    TestFalse(TEXT("A commit ends the session"), bStillActive);
    const TMap<FIntPoint, FOdysseyTileId> After = ReadTileIds(*Image);
    TArray<FIntPoint> Changed;
    Changed.Reserve(Before.Num());
    for (const TPair<FIntPoint, FOdysseyTileId>& Pair : Before)
    {
        const FOdysseyTileId* AfterId = After.Find(Pair.Key);
        if (!AfterId || !(*AfterId == Pair.Value))
        {
            Changed.Add(Pair.Key);
        }
    }
    TestEqual(TEXT("The commit replaces the edited tiles only"), Changed.Num(), 2);
    TestTrue(TEXT("The commit replaces the first edited tile"), Changed.Contains(FIntPoint(0, 0)));
    TestTrue(TEXT("The commit replaces the last edited tile"), Changed.Contains(FIntPoint(1, 1)));
    const bool bUndone = GEditor->UndoTransaction();
    TestTrue(TEXT("Undo the commit"), bUndone);

    TSharedPtr<FOdysseyRasterEditSession> Empty = FOdysseyRasterEditSession::Begin(FGuid::NewGuid(), *Image, FIntPoint(TestSize, TestSize));
    if (!TestTrue(TEXT("Begin a session without edit"), Empty.IsValid()))
    {
        return false;
    }
    const bool bEmptyCommitted = Empty->Commit();
    TestFalse(TEXT("A session without edit commits nothing"), bEmptyCommitted);
    const bool bEmptyStillActive = Empty->IsActive();
    TestFalse(TEXT("A session without edit ends at its commit"), bEmptyStillActive);
    return true;
}

// Remove with EOdysseyEditSessionAlpha::RestoredFromOriginal and the Original target of the session (TODO(GPU-tools)).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionPreserveAlphaTest, "Odyssey.Imaging.RasterEditSession.PreserveAlpha", Odyssey::RasterEditSessionTests::TestFlags)
/** A session preserving alpha shows and commits the edited colors with the alpha the tiles had at its beginning. */
bool FOdysseyRasterEditSessionPreserveAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeImage();
    // A transparent area, which an edit preserving alpha cannot paint.
    const FIntRect TransparentRect(50, 50, 60, 60);
    ::ULIS::FBlock Transparent(TestSize, TestSize, ::ULIS::Format_RGBAF);
    FMemory::Memzero(Transparent.Bits(), Transparent.BytesTotal());
    Odyssey::TiledImage::CopyFromBlock(*Image, Transparent, TransparentRect, TransparentRect.Min);
    const TArray<FLinearColor> Original = ReadImage(*Image);

    const FGuid Id = FGuid::NewGuid();
    TSharedPtr<FOdysseyRasterEditSession> Session = FOdysseyRasterEditSession::Begin(Id, *Image, FIntPoint(TestSize, TestSize), EOdysseyEditSessionAlpha::RestoredFromOriginal);
    if (!TestTrue(TEXT("Begin a session"), Session.IsValid()))
    {
        return false;
    }
    TestTrue(TEXT("The session preserves alpha"), Session->PreservesAlpha());

    // Erase an opaque area, and paint an opaque red over the transparent one.
    const FIntRect Erased(10, 10, 20, 20);
    ClearTarget(*Session, Erased);
    ::ULIS::FBlock Red(TestSize, TestSize, ::ULIS::Format_RGBAF);
    for (int32 Index = 0; Index < TestSize * TestSize; ++Index)
    {
        float* Pixel = reinterpret_cast<float*>(Red.Bits()) + Index * 4;
        Pixel[0] = 1.0f;
        Pixel[1] = 0.0f;
        Pixel[2] = 0.0f;
        Pixel[3] = 1.0f;
    }
    Odyssey::TiledImage::CopyBlockToRenderTarget(*Session->GetTarget(), EOdysseyTiledImageFormat::RGBA32F, Red, { TransparentRect });
    Session->Invalidate({ TransparentRect });

    FOdysseyRenderContext Context;
    FOdysseyRasterEditSession::AddOverrides(Context);
    const FOdysseyRenderOverride* Override = Context.Overrides.Find(Id);
    if (!TestNotNull(TEXT("The session overrides the content"), Override))
    {
        return false;
    }

    if (!TestTrue(TEXT("The session replaces the content"), bool(Override->ContentReplacement)))
    {
        return false;
    }
    TArray<FLinearColor> Expected = Original;
    for (int32 Y = Erased.Min.Y; Y < Erased.Max.Y; ++Y)
    {
        for (int32 X = Erased.Min.X; X < Erased.Max.X; ++X)
        {
            // The erased colors with the opaque alpha of the tiles.
            Expected[Y * TestSize + X] = FLinearColor(0.0f, 0.0f, 0.0f, 1.0f);
        }
    }
    for (int32 Y = TransparentRect.Min.Y; Y < TransparentRect.Max.Y; ++Y)
    {
        for (int32 X = TransparentRect.Min.X; X < TransparentRect.Max.X; ++X)
        {
            // The painted colors with the transparent alpha of the tiles.
            Expected[Y * TestSize + X] = FLinearColor(1.0f, 0.0f, 0.0f, 0.0f);
        }
    }
    // The views blend the replacement: transparent pixels show no color.
    const TArray<FLinearColor> Shown = ReadReplacement(Override->ContentReplacement);
    if (TestEqual(TEXT("Shown pixel count"), Shown.Num(), TestSize * TestSize))
    {
        TestTrue(TEXT("The views show the erased colors with the original alpha"), Shown[15 * TestSize + 15].Equals(FLinearColor(0.0f, 0.0f, 0.0f, 1.0f), 0.0001f));
        TestEqual(TEXT("The views show no painted pixel where the tiles were transparent"), Shown[55 * TestSize + 55].A, 0.0f);
        TestTrue(TEXT("The views show the other pixels unchanged"), Shown[40 * TestSize + 40].Equals(Original[40 * TestSize + 40], 0.0001f));
    }

    {
        FScopedTransaction Transaction(NSLOCTEXT("OdysseyRasterEditSessionTests", "CommitPreservingAlpha", "Commit edit session preserving alpha"));
        TestTrue(TEXT("Commit the session"), Session->Commit({ Erased, TransparentRect }));
    }
    ComparePixels(*this, TEXT("The tiles hold the colors with the original alpha"), Expected, ReadImage(*Image));
    return true;
}

// Remove with EOdysseyEditSessionAlpha::RestoredFromOriginal and the Original target of the session (TODO(GPU-tools)).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionPreserveAlphaAreaTest, "Odyssey.Imaging.RasterEditSession.PreserveAlphaPartialRender", Odyssey::RasterEditSessionTests::TestFlags)
/**
 * A session preserving alpha composes the colors of its target with the original alpha over the area a render samples only.
 * Renders of a part of the content, and through a transform, e.g. a cell out of pegs, show the composed pixels at their place.
 */
bool FOdysseyRasterEditSessionPreserveAlphaAreaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeImage();
    const TArray<FLinearColor> Original = ReadImage(*Image);
    const FGuid Id = FGuid::NewGuid();
    TSharedPtr<FOdysseyRasterEditSession> Session = FOdysseyRasterEditSession::Begin(Id, *Image, FIntPoint(TestSize, TestSize), EOdysseyEditSessionAlpha::RestoredFromOriginal);
    if (!TestTrue(TEXT("Begin a session"), Session.IsValid()))
    {
        return false;
    }

    if (!TestTrue(TEXT("The session preserves alpha"), Session->PreservesAlpha()))
    {
        return false;
    }
    // Erased pixels keep the opaque alpha of the tiles: they are shown black.
    const FIntRect Erased(10, 10, 20, 20);
    ClearTarget(*Session, Erased);
    FOdysseyRenderContext Context;
    FOdysseyRasterEditSession::AddOverrides(Context);
    const FOdysseyRenderOverride* Override = Context.Overrides.Find(Id);
    if (!TestNotNull(TEXT("The session overrides the content"), Override))
    {
        return false;
    }

    if (!TestTrue(TEXT("The session replaces the content"), bool(Override->ContentReplacement)))
    {
        return false;
    }

    struct FCase
    {
        const TCHAR* Name;
        FIntRect SourceRect;
        FMatrix Transform;
        /** The content pixel shown at a destination pixel. */
        FIntPoint Offset;
    };
    const FIntRect DestinationRect(0, 0, 40, 40);
    const FCase Cases[] = {
        { TEXT("part of the content"), FIntRect(5, 5, 45, 45), FMatrix::Identity, FIntPoint(5, 5) },
        { TEXT("translated content"), FIntRect(0, 0, 40, 40), FTranslationMatrix(FVector(-3.0, -4.0, 0.0)), FIntPoint(3, 4) },
    };
    for (const FCase& Case : Cases)
    {
        const TArray<FLinearColor> Shown = ReadReplacement(Override->ContentReplacement, Case.SourceRect, DestinationRect, Case.Transform);
        if (!TestEqual(FString::Printf(TEXT("Render of a %s: pixel count"), Case.Name), Shown.Num(), 40 * 40))
        {
            continue;
        }
        for (const FIntPoint& Pixel : { FIntPoint(1, 1), FIntPoint(10, 10), FIntPoint(30, 30), FIntPoint(38, 38) })
        {
            const FIntPoint ContentPixel = Pixel + Case.Offset;
            const FLinearColor Expected = Erased.Contains(ContentPixel) ? FLinearColor(0.0f, 0.0f, 0.0f, 1.0f)
                : Original[ContentPixel.Y * TestSize + ContentPixel.X];
            const FLinearColor& Actual = Shown[Pixel.Y * 40 + Pixel.X];
            TestTrue(FString::Printf(TEXT("Render of a %s shows content pixel (%d, %d): expected %s, got %s"), Case.Name,
                ContentPixel.X, ContentPixel.Y, *Expected.ToString(), *Actual.ToString()), Actual.Equals(Expected, 0.0001f));
        }
    }
    Session->End();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionRepeatedUpdateTest, "Odyssey.Imaging.RasterEditSession.RepeatedUpdates", Odyssey::RasterEditSessionTests::TestFlags)
/**
 * A tool updates the target of its session on every tick: the updates must not accumulate memory.
 * Uploading parts of a block creates no texture, places each part at its position, and the areas a session
 * remembers to render again when it ends stay a single area, however many times it is invalidated.
 */
bool FOdysseyRasterEditSessionRepeatedUpdateTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::RasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeImage();
    const FGuid Id = FGuid::NewGuid();
    TSharedPtr<FOdysseyRasterEditSession> Session = FOdysseyRasterEditSession::Begin(Id, *Image, FIntPoint(TestSize, TestSize));
    if (!TestTrue(TEXT("The session begins"), Session.IsValid()))
    {
        return false;
    }

    // The block differs from the image by its blue channel.
    ::ULIS::FBlock Block(TestSize, TestSize, ::ULIS::Format_RGBAF);
    for (int32 Y = 0; Y < TestSize; ++Y)
    {
        for (int32 X = 0; X < TestSize; ++X)
        {
            float* Pixel = reinterpret_cast<float*>(Block.PixelBits(static_cast<uint16>(X), static_cast<uint16>(Y)));
            Pixel[0] = X / float(TestSize);
            Pixel[1] = Y / float(TestSize);
            Pixel[2] = 0.25f;
            Pixel[3] = 1.0f;
        }
    }

    const TArray<FIntRect> Parts = { FIntRect(0, 0, 40, 40), FIntRect(50, 50, TestSize, TestSize) };
    const TFunction<int32()> CountTextures = []()
    {
        int32 Count = 0;
        for (TObjectIterator<UTexture2D> It; It; ++It)
        {
            Count += IsValid(*It) && !It->HasAnyFlags(RF_ClassDefaultObject) ? 1 : 0;
        }
        return Count;
    };
    const int32 TexturesBefore = CountTextures();
    constexpr int32 NumUpdates = 10;
    for (int32 Update = 0; Update < NumUpdates; ++Update)
    {
        TestTrue(TEXT("The parts are uploaded"), Odyssey::TiledImage::CopyBlockToRenderTarget(*Session->GetTarget(), EOdysseyTiledImageFormat::RGBA32F, Block, Parts));
    }
    TestEqual(TEXT("Uploads create no texture"), CountTextures() - TexturesBefore, 0);

    const TArray<FLinearColor> Pixels = ReadTarget(Session->GetTarget());
    const TFunction<float(int32, int32)> BlueAt = [&Pixels](int32 X, int32 Y) { return Pixels.IsValidIndex(Y * TestSize + X) ? Pixels[Y * TestSize + X].B : -1.0f; };
    TestEqual(TEXT("The first part is uploaded"), BlueAt(10, 10), 0.25f);
    TestEqual(TEXT("The second part is uploaded at its position"), BlueAt(60, 60), 0.25f);
    TestEqual(TEXT("The second part keeps its pixels"), Pixels.IsValidIndex(70 * TestSize + 55) ? Pixels[70 * TestSize + 55].R : -1.0f, 55 / float(TestSize));
    TestEqual(TEXT("Pixels between the parts are kept"), BlueAt(45, 45), 0.5f);

    TArray<FIntRect> Rendered;
    FDelegateHandle Handle = FOdysseyRasterEditSession::OnInvalidated().AddLambda([&Rendered, Id](const FGuid& RenderingId, const TArray<FIntRect>& Rects)
    {
        if (RenderingId == Id)
        {
            Rendered = Rects;
        }
    });
    for (int32 Update = 0; Update < NumUpdates; ++Update)
    {
        Session->Invalidate(Parts);
    }
    Session->End();
    FOdysseyRasterEditSession::OnInvalidated().Remove(Handle);
    TestEqual(TEXT("The session renders one area again when it ends"), Rendered.Num(), 1);
    TestEqual(TEXT("The area covers every invalidated part"), Rendered.Num() == 1 ? Rendered[0].ToString() : FString(), FIntRect(0, 0, TestSize, TestSize).ToString());
    return true;
}

#endif
