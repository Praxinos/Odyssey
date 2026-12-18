// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#include "Editing/OdysseyRasterEditSession.h"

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
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyRenderContext.h"
#include "OdysseyTiledImage.h"
#include "OdysseyTiledImageBlock.h"
#include "Tests/OdysseyImagingTestUtils.h"

namespace Odyssey::ImagingCoreRasterEditSessionTests
{
using Odyssey::ImagingTests::BeginImageEditSession;
using Odyssey::ImagingTests::ClearEditSessionTarget;
using Odyssey::ImagingTests::FillEditSessionPixels;
using Odyssey::ImagingTests::MakeEditSessionImage;
using Odyssey::ImagingTests::MakeEditSessionImagePixels;
using Odyssey::ImagingTests::ReadEditSessionImage;
constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
constexpr int32 TestSize = Odyssey::ImagingTests::EditSessionImageSize;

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

/**
 * Writes an opaque red into areas of the session target without invalidating them: the session is not told about them.
 * @return False when nothing was written.
 */
bool PaintTargetWithoutInvalidating(FOdysseyRasterEditSession& Session, const TArray<FIntRect>& Rects)
{
    UTextureRenderTarget2D* const Target = Session.GetTarget();
    if (!Target)
    {
        UE_LOGF(LogTemp, Warning, "The session has no target to paint.");
        return false;
    }

    ::ULIS::FBlock Red(TestSize, TestSize, ::ULIS::Format_RGBAF);
    float* const RedPixels = reinterpret_cast<float*>(Red.Bits());
    for (int32 Index = 0; Index < TestSize * TestSize; ++Index)
    {
        float* const Pixel = RedPixels + Index * 4;
        Pixel[0] = 1.0f;
        Pixel[1] = 0.0f;
        Pixel[2] = 0.0f;
        Pixel[3] = 1.0f;
    }
    return Odyssey::TiledImage::CopyBlockToRenderTarget(*Target, EOdysseyTiledImageFormat::RGBA32F, Red, Rects);
}

/** The opaque area the edit of BeginPreserveAlphaEdit() erases. */
const FIntRect PreserveAlphaErasedRect(10, 10, 20, 20);

/** The area BeginPreserveAlphaEdit() makes transparent in the image, then paints in the target of the session. */
const FIntRect PreserveAlphaTransparentRect(50, 50, 60, 60);

/**
 * Makes PreserveAlphaTransparentRect transparent in the test image, begins a session preserving alpha over the whole image,
 * erases PreserveAlphaErasedRect and paints an opaque red over PreserveAlphaTransparentRect in its target.
 * Remove with EOdysseyEditSessionAlpha::RestoredFromOriginal.
 *
 * @return The session, or null, with the errors added to the test, when it did not begin, does not preserve alpha or
 * could not be painted.
 */
TSharedPtr<FOdysseyRasterEditSession> BeginPreserveAlphaEdit(FAutomationTestBase& Test, const FGuid& Id, UOdysseyTiledImage& Image)
{
    // A transparent area, which an edit preserving alpha cannot paint.
    ::ULIS::FBlock Transparent(TestSize, TestSize, ::ULIS::Format_RGBAF);
    uint8* const TransparentBits = Transparent.Bits();
    const uint64 TransparentBytes = Transparent.BytesTotal();
    FMemory::Memzero(TransparentBits, TransparentBytes);
    Odyssey::TiledImage::CopyFromBlock(Image, Transparent, PreserveAlphaTransparentRect, PreserveAlphaTransparentRect.Min);

    const FIntPoint Size(TestSize, TestSize);
    TSharedPtr<FOdysseyRasterEditSession> Session = FOdysseyRasterEditSession::Begin(Id, Image, Size, EOdysseyEditSessionAlpha::RestoredFromOriginal);
    if (!Test.TestTrue(TEXT("Begin a session"), Session.IsValid()))
    {
        return nullptr;
    }

    const bool bPreservesAlpha = Session->PreservesAlpha();
    if (!Test.TestTrue(TEXT("The session preserves alpha"), bPreservesAlpha))
    {
        return nullptr;
    }

    // Erase an opaque area, and paint an opaque red over the transparent one.
    ClearEditSessionTarget(*Session, PreserveAlphaErasedRect);
    const TArray<FIntRect> Painted = { PreserveAlphaTransparentRect };
    const bool bPainted = PaintTargetWithoutInvalidating(*Session, Painted);
    if (!Test.TestTrue(TEXT("Paint the transparent area of the target"), bPainted))
    {
        return nullptr;
    }
    Session->Invalidate(Painted);
    return Session;
}

/**
 * A view preview showing the active edit sessions, which records the areas it is asked to render again.
 * It registers itself by address: build it in place, before the sessions it shows.
 */
struct FPreviewFixture
{
    /** Creates the preview of a view, keeps it showing the active sessions and records its invalidations. */
    FPreviewFixture()
        : RenderPreview(MakeShared<FOdysseyRenderPreview>())
        , EditPreview(RenderPreview)
    {
        FOdysseyRenderPreview::FOnInvalidated& Invalidated = RenderPreview->OnInvalidated();
        Invalidated.AddLambda([this](const TArray<FIntRect>& Rects) -> void
        {
            Invalidations.Append(Rects);
        });
    }

    FPreviewFixture(const FPreviewFixture&) = delete;
    FPreviewFixture& operator=(const FPreviewFixture&) = delete;

    /** The preview of a view, whose context holds the replacements of the active sessions. */
    TSharedRef<FOdysseyRenderPreview> RenderPreview;
    /** Keeps the context of the preview up to date with the active sessions. */
    FOdysseyRasterEditPreview EditPreview;
    /** The areas the preview was asked to render again, in order. */
    TArray<FIntRect> Invalidations;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionBeginRejectsEmptySizeTest, "Odyssey.Imaging.RasterEditSession.BeginRejectsEmptySize", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/** Begin() returns no session for an empty size. */
bool FOdysseyRasterEditSessionBeginRejectsEmptySizeTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    const TSharedPtr<FOdysseyRasterEditSession> Session = FOdysseyRasterEditSession::Begin(Id, *Image, FIntPoint::ZeroValue);
    TestFalse(TEXT("No session without size"), Session.IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionTargetStartsWithTilesTest, "Odyssey.Imaging.RasterEditSession.TargetStartsWithTiles", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/** The target of a new session holds the pixels of the tiles. */
bool FOdysseyRasterEditSessionTargetStartsWithTilesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    const TSharedPtr<FOdysseyRasterEditSession> Session = BeginImageEditSession(*this, Id, *Image);
    if (!Session)
    {
        return false;
    }

    // The pixels MakeEditSessionImage() wrote into the tiles, from their formula: Begin() renders the tiles, so a render of them is no oracle.
    const TArray<FLinearColor> Expected = MakeEditSessionImagePixels();
    UTextureRenderTarget2D* const Target = Session->GetTarget();
    const TArray<FLinearColor> TargetPixels = ReadTarget(Target);
    Odyssey::ImagingTests::ComparePixels(*this, TEXT("The target starts with the tiles"), Expected, TargetPixels, TestSize);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionPreviewShowsEditsTest, "Odyssey.Imaging.RasterEditSession.PreviewShowsEdits", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/** A view preview replaces the content of a session with its target: it renders the edits again and shows them, while the tiles are unchanged. */
bool FOdysseyRasterEditSessionPreviewShowsEditsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    FPreviewFixture Preview;
    const TSharedPtr<FOdysseyRasterEditSession> Session = BeginImageEditSession(*this, Id, *Image);
    if (!Session)
    {
        return false;
    }

    const FOdysseyRenderContext& Context = Preview.RenderPreview->GetContext();
    const FOdysseyRenderOverride* const Override = Context.Overrides.Find(Id);
    if (!TestNotNull(TEXT("The preview overrides the edited content"), Override))
    {
        return false;
    }

    const IOdysseyTextureRenderingAbility::FRenderFunction Replacement = Override->ContentReplacement;
    if (!TestTrue(TEXT("The preview replaces the edited content"), bool(Replacement)))
    {
        return false;
    }
    const bool bInvalidatedAtBegin = !Preview.Invalidations.IsEmpty();
    TestFalse(TEXT("Beginning a session renders nothing again"), bInvalidatedAtBegin);

    const FIntRect Erased(10, 10, 20, 20);
    ClearEditSessionTarget(*Session, Erased);
    const bool bEditInvalidated = Preview.Invalidations.Contains(Erased);
    TestTrue(TEXT("Edits invalidate the view"), bEditInvalidated);

    // The replacement draws the target over a cleared destination, pixel for pixel: the pixels of the image formula, which
    // are opaque and so shown as they are, and transparent black over the erased area.
    TArray<FLinearColor> ExpectedShown = MakeEditSessionImagePixels();
    FillEditSessionPixels(ExpectedShown, Erased, FLinearColor::Transparent);
    const TArray<FLinearColor> Shown = ReadReplacement(Replacement);
    Odyssey::ImagingTests::ComparePixels(*this, TEXT("The replacement shows the edit"), ExpectedShown, Shown, TestSize);

    const TArray<FLinearColor> ExpectedTiles = MakeEditSessionImagePixels();
    const TArray<FLinearColor> TilePixels = ReadEditSessionImage(*Image);
    Odyssey::ImagingTests::ComparePixels(*this, TEXT("The tiles are not edited"), ExpectedTiles, TilePixels, TestSize);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionBeginEndsPreviousSessionTest, "Odyssey.Imaging.RasterEditSession.BeginEndsPreviousSession", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/** Beginning another session of the same content ends the first one. */
bool FOdysseyRasterEditSessionBeginEndsPreviousSessionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    const TSharedPtr<FOdysseyRasterEditSession> First = BeginImageEditSession(*this, Id, *Image);
    if (!First)
    {
        return false;
    }

    const TSharedPtr<FOdysseyRasterEditSession> Second = BeginImageEditSession(*this, Id, *Image);
    if (!Second)
    {
        return false;
    }
    const bool bFirstStillActive = First->IsActive();
    TestFalse(TEXT("A content has a single session"), bFirstStillActive);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionEndDiscardsEditsTest, "Odyssey.Imaging.RasterEditSession.EndDiscardsEdits", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/** Ending a session releases its target, removes its replacement from the views, renders its edits again and leaves the tiles. */
bool FOdysseyRasterEditSessionEndDiscardsEditsTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    FPreviewFixture Preview;
    const TSharedPtr<FOdysseyRasterEditSession> Session = BeginImageEditSession(*this, Id, *Image);
    if (!Session)
    {
        return false;
    }

    const FOdysseyRenderContext& ContextBefore = Preview.RenderPreview->GetContext();
    const bool bOverriddenBefore = ContextBefore.Overrides.Contains(Id);
    if (!TestTrue(TEXT("The preview overrides the edited content"), bOverriddenBefore))
    {
        return false;
    }

    const FIntRect Erased(10, 10, 20, 20);
    ClearEditSessionTarget(*Session, Erased);
    // Forget the invalidation of the edit itself: only the end of the session must be seen below.
    Preview.Invalidations.Reset();
    const TWeakObjectPtr<UTextureRenderTarget2D> WeakTarget = Session->GetTarget();
    Session->End();

    bool bTargetReleased = true;
    if (const UTextureRenderTarget2D* const EndedTarget = WeakTarget.Get())
    {
        bTargetReleased = EndedTarget->GetResource() == nullptr;
    }
    TestTrue(TEXT("Ending a session releases its render target"), bTargetReleased);
    // Only the entry of this session: other sessions of the process may be active.
    const FOdysseyRenderContext& ContextAfter = Preview.RenderPreview->GetContext();
    const bool bOverriddenAfter = ContextAfter.Overrides.Contains(Id);
    TestFalse(TEXT("Ending a session removes its replacement"), bOverriddenAfter);
    const bool bEndInvalidated = Preview.Invalidations.Contains(Erased);
    TestTrue(TEXT("Ending a session renders its edits again"), bEndInvalidated);

    // The edit is discarded: the tiles still hold the pixels of the image formula.
    const TArray<FLinearColor> Expected = MakeEditSessionImagePixels();
    const TArray<FLinearColor> TilePixels = ReadEditSessionImage(*Image);
    Odyssey::ImagingTests::ComparePixels(*this, TEXT("Ending a session leaves the tiles"), Expected, TilePixels, TestSize);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionEndedSessionCommitsNothingTest, "Odyssey.Imaging.RasterEditSession.EndedSessionCommitsNothing", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/** A session that ended refuses to commit, and writes nothing into the tiles. */
bool FOdysseyRasterEditSessionEndedSessionCommitsNothingTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    const TSharedPtr<FOdysseyRasterEditSession> Session = BeginImageEditSession(*this, Id, *Image);
    if (!Session)
    {
        return false;
    }

    const FIntRect Erased(10, 10, 20, 20);
    ClearEditSessionTarget(*Session, Erased);
    Session->End();
    const bool bCommitted = Session->Commit({ Erased });
    TestFalse(TEXT("An ended session cannot be committed"), bCommitted);

    const TArray<FLinearColor> Expected = MakeEditSessionImagePixels();
    const TArray<FLinearColor> TilePixels = ReadEditSessionImage(*Image);
    Odyssey::ImagingTests::ComparePixels(*this, TEXT("An ended session leaves the tiles"), Expected, TilePixels, TestSize);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionCommitWritesEditedAreaTest, "Odyssey.Imaging.RasterEditSession.CommitWritesEditedArea", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/** Commit(Rects) writes the given areas of the target into the tiles, leaves the other tiles as they were, and ends the session. */
bool FOdysseyRasterEditSessionCommitWritesEditedAreaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    const TSharedPtr<FOdysseyRasterEditSession> Session = BeginImageEditSession(*this, Id, *Image);
    if (!Session)
    {
        return false;
    }

    // The committed edit, in the tile (0, 0), and pixels of the target that are not committed: in the same tile outside
    // the committed area, and in each of the tiles (1, 0), (0, 1) and (1, 1).
    const FIntRect Erased(10, 10, 20, 20);
    const TArray<FIntRect> NotCommitted = { FIntRect(30, 30, 35, 35), FIntRect(70, 10, 75, 15), FIntRect(10, 70, 15, 75), FIntRect(70, 70, 75, 75) };
    ClearEditSessionTarget(*Session, Erased);
    const bool bPainted = PaintTargetWithoutInvalidating(*Session, NotCommitted);
    if (!TestTrue(TEXT("Write pixels that are not committed into the target"), bPainted))
    {
        return false;
    }

    const bool bCommitted = Session->Commit({ Erased });
    TestTrue(TEXT("Commit the session"), bCommitted);
    const bool bStillActive = Session->IsActive();
    TestFalse(TEXT("A commit ends the session"), bStillActive);

    // The pixels of the image formula with the erased area transparent; a commit writing pixels outside the given
    // areas from the target would show the red pixels.
    TArray<FLinearColor> Expected = MakeEditSessionImagePixels();
    FillEditSessionPixels(Expected, Erased, FLinearColor::Transparent);
    const TArray<FLinearColor> TilePixels = ReadEditSessionImage(*Image);
    Odyssey::ImagingTests::ComparePixels(*this, TEXT("The tiles hold the edit"), Expected, TilePixels, TestSize);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionEditedRectsCoverEditedTilesTest, "Odyssey.Imaging.RasterEditSession.EditedRectsCoverEditedTiles", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/** A session remembers the areas its edits invalidate as whole tiles of the image, clipped to the target. */
bool FOdysseyRasterEditSessionEditedRectsCoverEditedTilesTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    const TSharedPtr<FOdysseyRasterEditSession> Session = BeginImageEditSession(*this, Id, *Image);
    if (!Session)
    {
        return false;
    }

    const TArray<FIntRect> InitialRects = Session->GetEditedRects();
    TestTrue(TEXT("A new session has no edited tile"), InitialRects.IsEmpty());
    // The first tile, and the last tile, which the edge of the target clips.
    const FIntRect FirstErased(10, 10, 20, 20);
    const FIntRect LastErased(70, 70, 75, 75);
    ClearEditSessionTarget(*Session, FirstErased);
    ClearEditSessionTarget(*Session, LastErased);
    const int32 TileSize = Image->GetTileSize();
    const TArray<FIntRect> Expected = { FIntRect(0, 0, TileSize, TileSize), FIntRect(TileSize, TileSize, TestSize, TestSize) };
    const TArray<FIntRect> EditedRects = Session->GetEditedRects();
    TestEqual(TEXT("The session remembers one rect per edited tile"), EditedRects.Num(), Expected.Num());
    const bool bHasFirstTile = EditedRects.Contains(Expected[0]);
    TestTrue(TEXT("The session remembers the whole first tile"), bHasFirstTile);
    const bool bHasLastTile = EditedRects.Contains(Expected[1]);
    TestTrue(TEXT("The session remembers the last tile, clipped to the target"), bHasLastTile);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionCommitWritesEditedTilesOnlyTest, "Odyssey.Imaging.RasterEditSession.CommitWritesEditedTilesOnly", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/** Commit() writes the tiles the edits invalidated, leaves the other tiles as they were, and ends the session. */
bool FOdysseyRasterEditSessionCommitWritesEditedTilesOnlyTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    const TSharedPtr<FOdysseyRasterEditSession> Session = BeginImageEditSession(*this, Id, *Image);
    if (!Session)
    {
        return false;
    }

    // Edits in the tiles (0, 0) and (1, 1), and pixels the session is never told about in the tiles (1, 0) and (0, 1).
    const FIntRect FirstErased(10, 10, 20, 20);
    const FIntRect LastErased(70, 70, 75, 75);
    const TArray<FIntRect> NotInvalidated = { FIntRect(70, 10, 75, 15), FIntRect(10, 70, 15, 75) };
    ClearEditSessionTarget(*Session, FirstErased);
    ClearEditSessionTarget(*Session, LastErased);
    const bool bPainted = PaintTargetWithoutInvalidating(*Session, NotInvalidated);
    if (!TestTrue(TEXT("Write pixels that are not invalidated into the target"), bPainted))
    {
        return false;
    }

    TArray<FIntRect> CommittedRects;
    Session->SetOnCommitted([&CommittedRects](const TArray<FIntRect>& Rects) -> void
    {
        CommittedRects = Rects;
    });
    const bool bCommitted = Session->Commit();
    TestTrue(TEXT("Commit the edited tiles"), bCommitted);
    const bool bStillActive = Session->IsActive();
    TestFalse(TEXT("A commit ends the session"), bStillActive);

    // The committed areas are the two edited tiles, the last one clipped to the target.
    const int32 TileSize = Image->GetTileSize();
    const FIntRect FirstTile(0, 0, TileSize, TileSize);
    const FIntRect LastTile(TileSize, TileSize, TestSize, TestSize);
    TestEqual(TEXT("The commit writes the edited tiles only"), CommittedRects.Num(), 2);
    const bool bWroteFirstTile = CommittedRects.Contains(FirstTile);
    TestTrue(TEXT("The commit writes the first edited tile"), bWroteFirstTile);
    const bool bWroteLastTile = CommittedRects.Contains(LastTile);
    TestTrue(TEXT("The commit writes the last edited tile"), bWroteLastTile);

    // The pixels of the image formula with both erased areas transparent; a commit writing the tile (1, 0) or (0, 1)
    // from the target would show the red pixels.
    TArray<FLinearColor> Expected = MakeEditSessionImagePixels();
    FillEditSessionPixels(Expected, FirstErased, FLinearColor::Transparent);
    FillEditSessionPixels(Expected, LastErased, FLinearColor::Transparent);
    const TArray<FLinearColor> TilePixels = ReadEditSessionImage(*Image);
    Odyssey::ImagingTests::ComparePixels(*this, TEXT("The tiles hold the edits of the edited tiles only"), Expected, TilePixels, TestSize);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionCommitWithoutEditEndsSessionTest, "Odyssey.Imaging.RasterEditSession.CommitWithoutEditEndsSession", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/** Commit() of a session nothing invalidated commits nothing and ends the session. */
bool FOdysseyRasterEditSessionCommitWithoutEditEndsSessionTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    const TSharedPtr<FOdysseyRasterEditSession> Session = BeginImageEditSession(*this, Id, *Image);
    if (!Session)
    {
        return false;
    }

    const bool bCommitted = Session->Commit();
    TestFalse(TEXT("A session without edit commits nothing"), bCommitted);
    const bool bStillActive = Session->IsActive();
    TestFalse(TEXT("A session without edit ends at its commit"), bStillActive);
    return true;
}

// Remove with EOdysseyEditSessionAlpha::RestoredFromOriginal and the Original target of the session (TODO(GPU-tools)).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionPreserveAlphaShowsOriginalAlphaTest, "Odyssey.Imaging.RasterEditSession.PreserveAlphaShowsOriginalAlpha", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/** The views show the colors edited by a session preserving alpha with the alpha the tiles had at its beginning. */
bool FOdysseyRasterEditSessionPreserveAlphaShowsOriginalAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    const TSharedPtr<FOdysseyRasterEditSession> Session = BeginPreserveAlphaEdit(*this, Id, *Image);
    if (!Session)
    {
        return false;
    }

    FOdysseyRenderContext Context;
    FOdysseyRasterEditSession::AddOverrides(Context);
    const FOdysseyRenderOverride* const Override = Context.Overrides.Find(Id);
    if (!TestNotNull(TEXT("The session overrides the content"), Override))
    {
        return false;
    }

    const IOdysseyTextureRenderingAbility::FRenderFunction Replacement = Override->ContentReplacement;
    if (!TestTrue(TEXT("The session replaces the content"), bool(Replacement)))
    {
        return false;
    }

    // The pixels of the image formula, with the erased colors under the opaque alpha of the tiles: an opaque black.
    // The views blend the replacement over a cleared destination, pixel for pixel: the painted pixels keep the transparent
    // alpha of the tiles, so they show no color, and the opaque ones are shown as they are.
    TArray<FLinearColor> ExpectedShown = MakeEditSessionImagePixels();
    FillEditSessionPixels(ExpectedShown, PreserveAlphaErasedRect, FLinearColor(0.0f, 0.0f, 0.0f, 1.0f));
    FillEditSessionPixels(ExpectedShown, PreserveAlphaTransparentRect, FLinearColor::Transparent);
    const TArray<FLinearColor> Shown = ReadReplacement(Replacement);
    Odyssey::ImagingTests::ComparePixels(*this, TEXT("The views show the edited colors with the original alpha"), ExpectedShown, Shown, TestSize);
    return true;
}

// Remove with EOdysseyEditSessionAlpha::RestoredFromOriginal and the Original target of the session (TODO(GPU-tools)).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionPreserveAlphaCommitsOriginalAlphaTest, "Odyssey.Imaging.RasterEditSession.PreserveAlphaCommitsOriginalAlpha", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/** The commit of a session preserving alpha writes the edited colors into the tiles with the alpha the tiles had at its beginning. */
bool FOdysseyRasterEditSessionPreserveAlphaCommitsOriginalAlphaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    const TSharedPtr<FOdysseyRasterEditSession> Session = BeginPreserveAlphaEdit(*this, Id, *Image);
    if (!Session)
    {
        return false;
    }

    const TArray<FIntRect> EditedRects = { PreserveAlphaErasedRect, PreserveAlphaTransparentRect };
    const bool bCommitted = Session->Commit(EditedRects);
    TestTrue(TEXT("Commit the session"), bCommitted);

    // The pixels of the image formula, with the erased colors under the opaque alpha of the tiles, an opaque black, and
    // the painted red under the transparent alpha the tiles had.
    TArray<FLinearColor> Expected = MakeEditSessionImagePixels();
    FillEditSessionPixels(Expected, PreserveAlphaErasedRect, FLinearColor(0.0f, 0.0f, 0.0f, 1.0f));
    FillEditSessionPixels(Expected, PreserveAlphaTransparentRect, FLinearColor(1.0f, 0.0f, 0.0f, 0.0f));
    const TArray<FLinearColor> TilePixels = ReadEditSessionImage(*Image);
    Odyssey::ImagingTests::ComparePixels(*this, TEXT("The tiles hold the colors with the original alpha"), Expected, TilePixels, TestSize);
    return true;
}

// Remove with EOdysseyEditSessionAlpha::RestoredFromOriginal and the Original target of the session (TODO(GPU-tools)).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionPreserveAlphaAreaTest, "Odyssey.Imaging.RasterEditSession.PreserveAlphaPartialRender", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/**
 * A session preserving alpha composes the colors of its target with the original alpha over the area a render samples only.
 * Renders of a part of the content, and through a transform, e.g. a cell out of pegs, show the composed pixels at their place.
 */
bool FOdysseyRasterEditSessionPreserveAlphaAreaTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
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
    ClearEditSessionTarget(*Session, Erased);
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
    // The content the views show, from the image formula rather than from a render: its opaque pixels, shown as they are,
    // with the erased ones an opaque black.
    TArray<FLinearColor> ExpectedContent = MakeEditSessionImagePixels();
    FillEditSessionPixels(ExpectedContent, Erased, FLinearColor(0.0f, 0.0f, 0.0f, 1.0f));
    const int32 DestinationWidth = DestinationRect.Width();
    const int32 DestinationHeight = DestinationRect.Height();
    for (const FCase& Case : Cases)
    {
        // Both cases map the destination pixels to content pixels one to one, by a whole offset, and the composed area
        // keeps a margin around the sampled pixels, which lie inside the content: every destination pixel, those of
        // the border included, shows exactly the content pixel at its position plus the offset.
        TArray<FLinearColor> Expected;
        Expected.Reserve(DestinationWidth * DestinationHeight);
        for (int32 PixelY = 0; PixelY < DestinationHeight; ++PixelY)
        {
            for (int32 PixelX = 0; PixelX < DestinationWidth; ++PixelX)
            {
                const FIntPoint ContentPixel = FIntPoint(PixelX, PixelY) + Case.Offset;
                Expected.Add(ExpectedContent[ContentPixel.Y * TestSize + ContentPixel.X]);
            }
        }

        const TArray<FLinearColor> Shown = ReadReplacement(Override->ContentReplacement, Case.SourceRect, DestinationRect, Case.Transform);
        const FString What = FString::Printf(TEXT("Render of a %s"), Case.Name);
        Odyssey::ImagingTests::ComparePixels(*this, *What, Expected, Shown, DestinationWidth);
    }
    Session->End();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyRasterEditSessionEndRendersInvalidatedBoundsOnceTest, "Odyssey.Imaging.RasterEditSession.EndRendersInvalidatedBoundsOnce", Odyssey::ImagingCoreRasterEditSessionTests::TestFlags)
/**
 * A tool invalidates its session on every tick: the invalidations must not accumulate memory.
 * The session renders again a single area when it ends, the bounds of what was invalidated, however many times it was.
 */
bool FOdysseyRasterEditSessionEndRendersInvalidatedBoundsOnceTest::RunTest(const FString& Parameters)
{
    using namespace Odyssey::ImagingCoreRasterEditSessionTests;
    TStrongObjectPtr<UOdysseyTiledImage> Image = MakeEditSessionImage();
    const FGuid Id = FGuid::NewGuid();
    const TSharedPtr<FOdysseyRasterEditSession> Session = BeginImageEditSession(*this, Id, *Image);
    if (!Session)
    {
        return false;
    }

    const TArray<FIntRect> Parts = { FIntRect(0, 0, 40, 40), FIntRect(50, 50, 80, 80) };
    constexpr int32 NumUpdates = 10;
    for (int32 Update = 0; Update < NumUpdates; ++Update)
    {
        Session->Invalidate(Parts);
    }

    // Listen from here on: the areas of the invalidations above are not recorded, only those the end of this session
    // renders again, every one of them.
    TArray<FIntRect> Rendered;
    FOdysseyRasterEditSession::FOnInvalidated& Invalidated = FOdysseyRasterEditSession::OnInvalidated();
    const FDelegateHandle Handle = Invalidated.AddLambda([&Rendered, Id](const FGuid& RenderingId, const TArray<FIntRect>& Rects) -> void
    {
        if (RenderingId == Id)
        {
            Rendered.Append(Rects);
        }
    });
    Session->End();
    Invalidated.Remove(Handle);

    const int32 NumRendered = Rendered.Num();
    if (!TestEqual(TEXT("The session renders one area again when it ends"), NumRendered, 1))
    {
        return false;
    }

    // The bounds of the parts (0, 0)-(40, 40) and (50, 50)-(80, 80): their smallest minimum and their largest maximum.
    const FIntRect ExpectedArea(0, 0, 80, 80);
    TestEqual(TEXT("The area covers every invalidated part"), Rendered[0], ExpectedArea);
    return true;
}

#endif
