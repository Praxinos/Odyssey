// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimationEditorFunctionLibrary.h"

#include "AssetToolsModule.h"

#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationEditorData.h"
#include "OdysseyAnimationFactory.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyAnimationCell.h"
#include "OdysseyRasterContent.h"
#include "OdysseyRasterContentBlocks.h"
#include "ULISLoaderModule.h"

DEFINE_LOG_CATEGORY_STATIC(LogOdysseyAnimationEditorFunctionLibrary, Log, All);

#define LOCTEXT_NAMESPACE "UOdysseyAnimationEditorFunctionLibrary"

UOdysseyAnimation*
UOdysseyAnimationEditorFunctionLibrary::CreateAnimationAsset(FString AssetName, FString PackagePath, int Width, int Height, EOdysseyAnimationFormat Format, float FramesPerSecond, TSubclassOf<class UOdysseyAnimationLayer> DefaultLayerClass)
{
    if (AssetName.IsEmpty())
        return nullptr;

    if (PackagePath.IsEmpty())
        return nullptr;

    if (Width <= 0 || Height <= 0)
        return nullptr;

    if (FramesPerSecond < 0.f)
        return nullptr;

    UOdysseyAnimationFactory* factory = NewObject<UOdysseyAnimationFactory>();
    factory->Width = Width;
    factory->Height = Height;
    factory->Format = Format;
    factory->FrameRate = FFrameRate( FramesPerSecond, 1.f );
    factory->DefaultLayerClass = DefaultLayerClass.Get() ? DefaultLayerClass.Get() : UOdysseyAnimationLayerImageRaster::StaticClass();

    IAssetTools& assetTools = FAssetToolsModule::GetModule().Get();
    UOdysseyAnimation* animation = Cast<UOdysseyAnimation>(
        assetTools.CreateAsset(
            AssetName,
            PackagePath,
            UOdysseyAnimation::StaticClass(),
            factory
        )
    );

    return animation;
}

UOdysseyAnimationLayerStack*
UOdysseyAnimationEditorFunctionLibrary::GetLayerStack(const UOdysseyAnimation* Animation)
{
    if (!IsValid(Animation))
    {
        UE_LOGF(LogOdysseyAnimationEditorFunctionLibrary, Warning, "GetLayerStack: invalid animation %ls", *GetNameSafe(Animation));
        return nullptr;
    }

    return OdysseyAnimationEditor::GetLayerStack(Animation);
}

UOdysseyAnimation*
UOdysseyAnimationEditorFunctionLibrary::GetLayerStackAnimation(UOdysseyLayerStack* Layerstack)
{
    UOdysseyAnimationLayerStack* AnimationLayerStack = Cast<UOdysseyAnimationLayerStack>(Layerstack);
    if (!IsValid(AnimationLayerStack))
        return nullptr;

    return AnimationLayerStack->GetAnimation();
}

UOdysseyAnimation*
UOdysseyAnimationEditorFunctionLibrary::GetLayerAnimation(UOdysseyLayer* Layer)
{
    UOdysseyAnimationLayer* AnimationLayer = Cast<UOdysseyAnimationLayer>(Layer);
    if (!IsValid(AnimationLayer))
        return nullptr;

    return AnimationLayer->GetAnimation();
}

UOdysseyAnimation*
UOdysseyAnimationEditorFunctionLibrary::GetCellAnimation(UOdysseyAnimationCell* Cell)
{
    if (!IsValid(Cell))
        return nullptr;

    return Cell->GetAnimation();
}

//---

//static
void
UOdysseyAnimationEditorFunctionLibrary::Fill( UOdysseyAnimationCellImageRaster* iCell, const FLinearColor& iColor )
{
    //FScopedTransaction ScopedTransaction( LOCTEXT( "animation-cell-raster.fill", "Fill" ) );

    FOdysseyRasterContent& content = iCell->GetRasterContent();
    const ::ULIS::FColor fillColor = ::ULIS::FColor::FromRGBAF( iColor.R, iColor.G, iColor.B, iColor.A );
    const bool bWritten = Odyssey::RasterContentBlocks::EditBlock( content,
        [&fillColor]( ::ULIS::FBlock& ioBlock ) -> void
        {
            const ::ULIS::eFormat format = ioBlock.Format();
            ::ULIS::FContext& ctx = IULISLoaderModule::StaticFindOrAddContext( format );
            ctx.Fill( ioBlock, fillColor );
            ctx.Finish();
        }
    );
    if( !bWritten )
    {
        UE_LOGF( LogOdysseyAnimationEditorFunctionLibrary, Warning, "Fill: nothing was written to %ls", *GetNameSafe( iCell ) );
    }
}

#undef LOCTEXT_NAMESPACE
