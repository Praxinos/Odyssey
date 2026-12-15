// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyPainterEditorTextureSource.h"

#include "Editor.h"

#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyRenderContext.h"
#include "OdysseyTextureLayerStack.h"
#include "OdysseyTextureLayerStackUserData.h"
#include "OdysseyTextureLayerImageRaster.h"
#include "OdysseyTextureLayerImageVector.h"
#include "ULISLoaderModule.h"
#include "Undo/OdysseyVectorUndoSceneClear.h"
#include "OdysseyMediaRaster.h"
#include "OdysseyRasterContent.h"
#include "OdysseyMediaVector.h"
#include "OdysseyPixelFormat.h"
#include "ScopedTransaction.h"
#include "TextureCompiler.h"

#include "OdysseyVectorEngine.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorCell.h"
#include "OdysseyRasterContentBlocks.h"
#include "UObject/OdysseyObjectEditorUtils.h"
#include "Engine/TextureRenderTarget2D.h"

#define LOCTEXT_NAMESPACE "TextureEditor"

const FGuid&
FOdysseyPainterEditorTextureSource::StaticId()
{
    static FGuid id = FGuid::NewGuid();
    return id;
}

FOdysseyPainterEditorTextureSource::~FOdysseyPainterEditorTextureSource()
{

}

FOdysseyPainterEditorTextureSource::FOdysseyPainterEditorTextureSource(UTexture2D* iTexture)
    : mTexture(iTexture)
{
}

const FGuid&
FOdysseyPainterEditorTextureSource::Id() const
{
    return StaticId();
}

int
FOdysseyPainterEditorTextureSource::Width() const
{
    return mTexture->Source.GetSizeX();
}

int
FOdysseyPainterEditorTextureSource::Height() const
{
    return mTexture->Source.GetSizeY();
}

void
FOdysseyPainterEditorTextureSource::Activate(FOdysseyPainterEditor* iEditor)
{
    AddEditedObject(mTexture);

    InitTextureUserData();

    UOdysseyTextureLayerStack* layerStack = GetLayerStack();
    if ( layerStack )
    {
        layerStack->ActivateTextureFastUpdate();
        RasterEditPreview = MakeShared<FOdysseyRasterEditPreview>(MakeShared<FOdysseyRenderPreview>());
        layerStack->SetRenderPreview(RasterEditPreview->GetPreview());
    }

    FOdysseyPainterEditorSource::Activate(iEditor);
}

void
FOdysseyPainterEditorTextureSource::Inactivate()
{
    RemoveEditedObject(mTexture);

    UOdysseyTextureLayerStack* layerStack = GetLayerStack();
    if ( layerStack )
        layerStack->InactivateTextureFastUpdate();
    RasterEditPreview.Reset();

    FOdysseyPainterEditorSource::Inactivate();
}

UTexture*
FOdysseyPainterEditorTextureSource::DisplayTexture() const
{
    return mTexture;
}

UTexture2D*
FOdysseyPainterEditorTextureSource::GetTexture() const
{
    return mTexture;
}

UOdysseyTextureLayerStack*
FOdysseyPainterEditorTextureSource::GetLayerStack() const
{
    UOdysseyTextureLayerStackUserData* userData = TextureUserData();
    if (!userData)
        return nullptr;

    return userData->GetLayerStack();
}

UOdysseyTextureLayerStackUserData*
FOdysseyPainterEditorTextureSource::TextureUserData() const
{
    if ( !mTexture )
        return nullptr;

    return Cast<UOdysseyTextureLayerStackUserData>(mTexture->GetAssetUserDataOfClass(UOdysseyTextureLayerStackUserData::StaticClass()));
}

void
FOdysseyPainterEditorTextureSource::InitTextureUserData()
{
    UOdysseyTextureLayerStackUserData* userData = TextureUserData();
    if (userData)
        return;

    //Init user data
    userData = NewObject<UOdysseyTextureLayerStackUserData>(mTexture, NAME_None, RF_Public);
    userData->InitWithDefaultLayerStack();
    //userData->InitWithEmptyLayerStack();

    // Notify for changes
    mTexture->AddAssetUserData( userData );
    mTexture->PostEditChange();
}

FOdysseyMediaProvider
FOdysseyPainterEditorTextureSource::GetCurrentMediaProvider()
{
    UOdysseyTextureLayerStack* layerStack = GetLayerStack();
    if (!layerStack)
        return FOdysseyMediaProvider();

    UOdysseyTextureLayer* currentLayer = Cast<UOdysseyTextureLayer>(layerStack->GetCurrentLayer());
    if (!currentLayer)
        return FOdysseyMediaProvider();

    return currentLayer->GetMediaProvider(0);
}


//--------------------------------------------------------------------------------------
//----------------------------------------------------------------------- Common Actions

void
FOdysseyPainterEditorTextureSource::Clear()
{
    UOdysseyLayerStack* layerStack = GetLayerStack();
    if ( !layerStack )
        return;

    //UOdysseyTextureLayerImageRaster* currentLayerRaster = Cast<UOdysseyTextureLayerImageRaster>(layerStack->GetCurrentLayer());
    //UOdysseyTextureLayerImageVector* currentLayerVector = Cast<UOdysseyTextureLayerImageVector>(layerStack->GetCurrentLayer());

    #if WITH_EDITOR
        FScopedTransaction ScopedTransaction(LOCTEXT("actions.clear", "Clear"));
    #endif

    UOdysseyLayer* currentLayer = layerStack->GetCurrentLayer();
    if (!currentLayer)
        return;

    FOdysseyMediaProvider mediaProvider = currentLayer->GetMediaProvider(0);
    if ( mediaProvider.IsLocked() )
        return;

    if ( mediaProvider.HasMedia<FOdysseyMediaRaster>() )
    {
        TArray<TSharedPtr<FOdysseyMediaRaster>> mediasRaster = mediaProvider.GetOrCreateMedias<FOdysseyMediaRaster>();
        for (TSharedPtr<FOdysseyMediaRaster> mediaRaster : mediasRaster)
        {
            TSharedPtr<FOdysseyRasterContent> content = mediaRaster->GetContent();
            if (!content)
                continue;

            content->Clear();
        }
    }
    else if (mediaProvider.HasMedia<FOdysseyMediaVector>())
    {
        UOdysseyTextureLayerImageVector* imageVectorLayer = Cast<UOdysseyTextureLayerImageVector>(currentLayer);
        TArray<TSharedPtr<FOdysseyMediaVector>> mediasVector = mediaProvider.GetOrCreateMedias<FOdysseyMediaVector>();

        for (TSharedPtr<FOdysseyMediaVector> mediaVector : mediasVector)
        {
            FOdysseyVectorCell* vectorCell = mediaVector->GetScene()->GetCell();

            // needed for undos
            if (GUndo)
            {
                FOdysseyVectorUndo* undo = new FOdysseyVectorUndoSceneClear( mediaVector->GetScene() );
                GUndo->StoreUndo(GEditor, TUniquePtr<FOdysseyVectorUndo>(undo));
                RecordCurrentFrameUndo();
            }

            vectorCell->SetScene(new FOdysseyVectorGroupPaint("Scene") );
            vectorCell->GetLayer()->RequestRedraw( vectorCell, 0 );
        }

        if( imageVectorLayer )
        {
            imageVectorLayer->GetVectorLayer()->Update( FOdysseyVectorObject::UPDATE_PAINTGROUPS );
        }
    }
}

void
FOdysseyPainterEditorTextureSource::ClearFromCopyBlock(TSharedPtr<::ULIS::FBlock> iCopyBlock)
{
    if (!iCopyBlock)
        return;

    const FIntRect visibleRect = Odyssey::RasterContentBlocks::FindVisibleRect(*iCopyBlock);
    if (visibleRect.Area() <= 0)
        return;

    UOdysseyLayerStack* layerStack = GetLayerStack();
    if (!layerStack)
        return;

#if WITH_EDITOR
    FScopedTransaction ScopedTransaction(LOCTEXT("actions.cut", "Cut"));
#endif

    UOdysseyLayer* currentLayer = layerStack->GetCurrentLayer();
    if (!currentLayer)
        return;

    FOdysseyMediaProvider mediaProvider = currentLayer->GetMediaProvider(0);
    if (mediaProvider.IsLocked())
        return;

    if (mediaProvider.HasMedia<FOdysseyMediaRaster>())
    {
        TArray<TSharedPtr<FOdysseyMediaRaster>> mediasRaster = mediaProvider.GetOrCreateMedias<FOdysseyMediaRaster>();
        for (TSharedPtr<FOdysseyMediaRaster> mediaRaster : mediasRaster)
        {
            TSharedPtr<FOdysseyRasterContent> content = mediaRaster->GetContent();
            if (!content)
                continue;

            // Only the area of the copied pixels is read and written.
            Odyssey::RasterContentBlocks::EditBlock(*content, visibleRect,
                [&](::ULIS::FBlock& iBlock, const FIntRect& iArea)
                {
                    ::ULIS::FContext& ctx = IULISLoaderModule::StaticFindOrAddContext(iBlock.Format());
                    ctx.Blend(
                        *iCopyBlock,
                        iBlock,
                        ::ULIS::FRectI::FromXYWH(iArea.Min.X, iArea.Min.Y, iArea.Width(), iArea.Height()),
                        ::ULIS::FVec2I(0, 0),
                        ::ULIS::Blend_Normal,
                        ::ULIS::Alpha_Sub,
                        1.f,
                        ::ULIS::FSchedulePolicy::AsyncCacheEfficient,
                        0,
                        nullptr,
                        nullptr
                    );

                    ctx.Finish();
                }
            );
        }
    }
}

void FOdysseyPainterEditorTextureSource::PasteBlockToCurrentLayer(TSharedPtr<::ULIS::FBlock> iBlock)
{
    if (!iBlock)
        return;

    UOdysseyLayerStack* layerStack = GetLayerStack();
    if (!layerStack)
        return;

#if WITH_EDITOR
    FScopedTransaction ScopedTransaction(LOCTEXT("actions.paste", "Paste"));
#endif

    UOdysseyLayer* currentLayer = layerStack->GetCurrentLayer();
    if (!currentLayer)
        return;

    FOdysseyMediaProvider mediaProvider = currentLayer->GetMediaProvider(0);
    if (mediaProvider.IsLocked())
        return;


    if (mediaProvider.HasMedia<FOdysseyMediaRaster>())
    {
        int width = GetLayerStack()->GetTexture()->GetSizeX();
        int height = GetLayerStack()->GetTexture()->GetSizeY();
        ::ULIS::eFormat format = ULISFormatForTextureSourceFormat(GetLayerStack()->GetTexture()->Source.GetFormat());

        TSharedPtr<::ULIS::FBlock> copyBlock = MakeShared<::ULIS::FBlock>(width, height, format);

        ::ULIS::FContext& ctx = IULISLoaderModule::StaticFindOrAddContext(format);
        ctx.Clear(*copyBlock);
        ctx.Finish();

        ctx.ConvertFormat(
            *iBlock,
            *copyBlock,
            iBlock->Rect(),
            ::ULIS::FVec2I(0, 0),
            ::ULIS::FSchedulePolicy::AsyncCacheEfficient,
            0,
            nullptr,
            nullptr);

        ctx.Finish();

        const FIntRect visibleRect = Odyssey::RasterContentBlocks::FindVisibleRect(*copyBlock);
        if (visibleRect.Area() <= 0)
            return;

        TArray<TSharedPtr<FOdysseyMediaRaster>> mediasRaster = mediaProvider.GetOrCreateMedias<FOdysseyMediaRaster>();
        for (TSharedPtr<FOdysseyMediaRaster> mediaRaster : mediasRaster)
        {
            TSharedPtr<FOdysseyRasterContent> content = mediaRaster->GetContent();
            if (!content)
                continue;

            // Only the area of the pasted pixels is read and written.
            Odyssey::RasterContentBlocks::EditBlock(*content, visibleRect,
                [&](::ULIS::FBlock& iBlock, const FIntRect& iArea)
                {
                    ctx.Blend(
                        *copyBlock,
                        iBlock,
                        ::ULIS::FRectI::FromXYWH(iArea.Min.X, iArea.Min.Y, iArea.Width(), iArea.Height()),
                        ::ULIS::FVec2I(0, 0),
                        ::ULIS::Blend_Normal,
                        ::ULIS::Alpha_Add,
                        1.f,
                        ::ULIS::FSchedulePolicy::AsyncCacheEfficient,
                        0,
                        nullptr,
                        nullptr);

                    ctx.Finish();

                }
            );
        }
    }
}

void
FOdysseyPainterEditorTextureSource::PasteBlockToNewLayer( TSharedPtr<::ULIS::FBlock> iBlock )
{
    if (!iBlock)
        return;

    if (GetCurrentMediaProvider().IsLocked())
        return;

    if (!GetCurrentMediaProvider().HasMedia<FOdysseyMediaRaster>())
        return;

#if WITH_EDITOR
    FScopedTransaction ScopedTransaction(LOCTEXT("actions.paste", "Paste"));
#endif
    GetLayerStack()->Modify();

    UOdysseyTextureLayerImageRaster* layer = Cast< UOdysseyTextureLayerImageRaster >(GetLayerStack()->AddLayer(UOdysseyTextureLayerImageRaster::StaticClass()));
    GetLayerStack()->SetCurrentLayer(layer);

    // Only the area of the pasted pixels is written into the new layer.
    Odyssey::RasterContentBlocks::WriteBlock(layer->GetRasterContent(), *iBlock, { Odyssey::RasterContentBlocks::FindVisibleRect(*iBlock) });
}

bool FOdysseyPainterEditorTextureSource::IsValid() const
{
    return ( mTexture != nullptr && mTexture->IsValidLowLevel() );
}

#undef LOCTEXT_NAMESPACE
