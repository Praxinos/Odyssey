// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Engine/TextureRenderTarget2D.h"
#include "Memory/SharedBuffer.h"
#include "Misc/AutomationTest.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

#include "OdysseyAnimationCookedImages.h"
#include "OdysseyAnimationImageCompressor.h"
#include "OdysseyAnimationImageStream.h"
#include "OdysseyAnimationImageTexture.h"

#include "Tests/OdysseyAnimationTestUtils.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOdysseyAnimationImageTextureDrawTest, "Odyssey.Animation.Stream.DrawShowsCanvasOfCompressedImage", Odyssey::AnimationTests::EditorFlags)
/**
 * A 5x3 canvas stored in an 8x4 block-compressed image is drawn alone: no pixel of the target shows the pixels that
 * complete the image to whole blocks.
 */
bool FOdysseyAnimationImageTextureDrawTest::RunTest(const FString& Parameters)
{
    const TOptional<FOdysseyAnimationCookFormat> Format = Odyssey::AnimationTests::ResolveWindowsFormat(*this, TC_Default, EOdysseyAnimationCookAlpha::Dropped);
    if (!Format.IsSet())
    {
        return false;
    }

    // Red canvas, blue completion: colours a block of two colours stores exactly.
    const FIntPoint CanvasSize(5, 3);
    const FIntPoint Extent(8, 4);
    TArray<FColor> Pixels;
    Pixels.Reserve(Extent.X * Extent.Y);
    for (int32 Row = 0; Row < Extent.Y; Row++)
    {
        for (int32 Column = 0; Column < Extent.X; Column++)
        {
            const bool bIsCanvas = Column < CanvasSize.X && Row < CanvasSize.Y;
            if (bIsCanvas)
            {
                Pixels.Add(FColor::Red);
            }
            else
            {
                Pixels.Add(FColor::Blue);
            }
        }
    }
    const FMemoryView PixelsView = MakeMemoryView(Pixels);
    const FSharedBuffer Block = FOdysseyAnimationImageCompressor::CompressPixels(PixelsView, Extent, *Format, TEXTVIEW("DrawShowsCanvasOfCompressedImage"));
    if (!TestFalse(TEXT("Compressed block is null"), Block.IsNull()))
    {
        return false;
    }

    const FIntPoint Extents[] = { Extent };
    FOdysseyAnimationCookedImages CookedImages(Format->PixelFormat, Extents);
    const FMemoryView BlockView = Block.GetView();
    CookedImages.WriteBlock(0, BlockView);
    FOdysseyAnimationImageStream Stream(CookedImages);
    const TSharedPtr<const FOdysseyAnimationImageTexture> ImageTexture = Stream.Acquire(0, EOdysseyAnimationLateImageBehaviour::Wait);
    if (!TestTrue(TEXT("Stream gave a texture"), ImageTexture.IsValid()))
    {
        return false;
    }

    UTextureRenderTarget2D* const NewTarget = NewObject<UTextureRenderTarget2D>();
    const TStrongObjectPtr<UTextureRenderTarget2D> Target(NewTarget);
    NewTarget->InitCustomFormat(CanvasSize.X, CanvasSize.Y, PF_A32B32G32R32F, true);
    NewTarget->UpdateResourceImmediate(true);
    FTextureRenderTargetResource* const TargetResource = NewTarget->GameThread_GetRenderTargetResource();
    if (!TestNotNull(TEXT("Render target resource"), TargetResource))
    {
        return false;
    }

    const FIntRect CanvasRect(FIntPoint::ZeroValue, CanvasSize);
    ENQUEUE_RENDER_COMMAND(OdysseyAnimationImageTextureDrawTest)(
        [ImageTexture, TargetResource, CanvasRect](FRHICommandListImmediate& RHICmdList) -> void
        {
            FRDGBuilder GraphBuilder(RHICmdList);
            const FRDGTextureRef Destination = TargetResource->GetRenderTargetTexture(GraphBuilder);
            AddClearRenderTargetPass(GraphBuilder, Destination, FLinearColor::Transparent, CanvasRect);
            ImageTexture->AddDrawPass(GraphBuilder, Destination, CanvasRect, CanvasRect);
            GraphBuilder.Execute();
        });
    FlushRenderingCommands();

    TArray<FLinearColor> TargetPixels;
    FReadSurfaceDataFlags ReadFlags(RCM_MinMax);
    ReadFlags.SetLinearToGamma(false);
    const bool bIsRead = TargetResource->ReadLinearColorPixels(TargetPixels, ReadFlags);
    if (!TestTrue(TEXT("Target pixels are read"), bIsRead))
    {
        return false;
    }

    const int32 NumPixels = TargetPixels.Num();
    if (!TestEqual(TEXT("Number of target pixels"), NumPixels, CanvasSize.X * CanvasSize.Y))
    {
        return false;
    }

    for (int32 PixelIndex = 0; PixelIndex < NumPixels; PixelIndex++)
    {
        const bool bIsRed = TargetPixels[PixelIndex].Equals(FLinearColor::Red, 0.02f);
        if (!bIsRed)
        {
            const FString Colour = TargetPixels[PixelIndex].ToString();
            const FString Message = FString::Printf(TEXT("Pixel %d of the target is %s instead of red."), PixelIndex, *Colour);
            AddError(Message);
            return false;
        }
    }
    return true;
}
#endif
