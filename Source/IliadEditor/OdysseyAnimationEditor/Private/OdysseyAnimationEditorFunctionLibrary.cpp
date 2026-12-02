// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyAnimationEditorFunctionLibrary.h"

#include "AssetToolsModule.h"

#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationFactory.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyAnimationCell.h"
#include "OdysseyRasterBlock.h"
#include "OdysseyRasterBlockMutator.h"
#include "ULISLoaderModule.h"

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

    TSharedPtr<FOdysseyRasterBlock> rasterBlock = iCell->GetRasterBlock();

    FOdysseyRasterBlockMutator mutator( rasterBlock );
    mutator.EditTilesFromRects(
        { ::ULIS::FRectI::FromXYWH( 0, 0, rasterBlock->GetWidth(), rasterBlock->GetHeight() ) },
        [&]( TSharedPtr<::ULIS::FBlock> iBlock, const FOdysseyInvalidTileMap& iTileMap ) -> TArray<::ULIS::FEvent>
        {
            ::ULIS::FContext& ctx = IULISLoaderModule::StaticFindOrAddContext( rasterBlock->GetFormat() );
            ::ULIS::FEvent eventFill;
            ctx.Fill( *iBlock, ::ULIS::FColor::FromRGBAF( iColor.R, iColor.G, iColor.B, iColor.A ), ::ULIS::FRectI::Auto, ::ULIS::FSchedulePolicy::CacheEfficient, 0, nullptr, &eventFill );
            return { eventFill };
        }
    );
    mutator.Commit();
}

#undef LOCTEXT_NAMESPACE
