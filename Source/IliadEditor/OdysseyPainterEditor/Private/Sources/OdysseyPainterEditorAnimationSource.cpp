// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyPainterEditorAnimationSource.h"

#include "Engine/TextureRenderTarget2D.h"
#include "ScopedTransaction.h"

#include "OdysseyAnimation.h"
//#include "OdysseyAnimationTexture.h"
#include "OdysseyAnimationCellImageRaster.h"
#include "OdysseyAnimationCurrentFrameMutator.h"
#include "OdysseyAnimationLayer.h"
#include "OdysseyAnimationLayerImageRaster.h"
#include "OdysseyAnimationLayerImageVector.h"
#include "OdysseyAnimationLayerStack.h"
#include "OdysseyAnimationPlayer.h"
#include "Editing/OdysseyRasterEditSession.h"
#include "OdysseyRenderContext.h"
#include "OdysseyLayerStackSelection.h"
#include "OdysseyAnimationCellsSelection.h"
#include "OdysseyMediaRaster.h"
#include "OdysseyRasterContent.h"
#include "OdysseyMediaVector.h"
#include "OdysseyPainterEditor.h"
#include "OdysseyPainterEditorAnimationFlipSystem.h"
#include "OdysseySurfaceTexture2DEditable.h"
#include "OdysseyVectorCell.h"
#include "OdysseyVectorEngine.h"
#include "OdysseyVectorGroupPaint.h"
#include "OdysseyVectorLayer.h"
#include "ULISLoaderModule.h"
#include "Undo/OdysseyVectorUndoSceneClear.h"
#include "UObject/OdysseyObjectEditorUtils.h"
#include <ULIS>
#include "OdysseyAnimationEditorData.h"
#include "OdysseyRasterContentBlocks.h"


#define LOCTEXT_NAMESPACE "AnimationEditor"

const FGuid&
FOdysseyPainterEditorAnimationSource::StaticId()
{
    static FGuid id = FGuid::NewGuid();
    return id;
}

FOdysseyPainterEditorAnimationSource::~FOdysseyPainterEditorAnimationSource()
{
}

FOdysseyPainterEditorAnimationSource::FOdysseyPainterEditorAnimationSource(UOdysseyAnimation* iAnimation)
    : mAnimation( iAnimation )
    //, mTexture( NewObject<UOdysseyAnimationTexture>() )
    , mPlayer ( NewObject<UOdysseyAnimationPlayer>() )
    , mEditor( nullptr )
{
    mPlayer->SetIgnorePrePostBehaviour(true);
    mPlayer->SetStopBehaviour(EOdysseyAnimationPlayerStopBehaviour::SeekToCurrentFrame);

    // An animation opened for editing gets its layer stack here if it has no source yet; the rest of the editor only reads it.
    OdysseyAnimationEditor::GetOrCreateLayerStack(mAnimation);
}

const FGuid&
FOdysseyPainterEditorAnimationSource::Id() const
{
    return StaticId();
}

int
FOdysseyPainterEditorAnimationSource::Width() const
{
    return mAnimation->GetWidth();
}

int
FOdysseyPainterEditorAnimationSource::Height() const
{
    return mAnimation->GetHeight();
}

void
FOdysseyPainterEditorAnimationSource::Activate(FOdysseyPainterEditor* iEditor)
{
    mEditor = iEditor;

    AddEditedObject(mAnimation);

    mPlayer->SetAnimation(mAnimation);

    //Seek at current frame
    ActivatePlayer(GetAnimationPlayer());
    IOdysseyRenderingAbility::OnRenderingChangedDelegate().AddRaw(this, &FOdysseyPainterEditorAnimationSource::OnRenderingChanged);

    FOdysseyPainterEditorSource::Activate(iEditor);
}

void
FOdysseyPainterEditorAnimationSource::ActivatePlayer(UOdysseyAnimationPlayer* iPlayer)
{
    TAttribute<EOdysseyRenderingType> renderType = MakeAttributeLambda(
        [this, iPlayer]() -> EOdysseyRenderingType
        {
            if (iPlayer->GetStatus() == EOdysseyAnimationPlayerStatus::Playing || iPlayer->GetStatus() == EOdysseyAnimationPlayerStatus::Paused )
                return EOdysseyRenderingType::Render;

            if (mEditor->GetAnimationFlipSystem()->IsFlipping() )
                return EOdysseyRenderingType::Render;

            return EOdysseyRenderingType::Editor;
        }
    );
    TAttribute<EOdysseyRenderingFlags> RenderFlags = MakeAttributeLambda(
        [this, iPlayer]() -> EOdysseyRenderingFlags
        {
            const EOdysseyAnimationPlayerStatus Status = iPlayer->GetStatus();
            const bool bIsPlayingOrPaused = Status == EOdysseyAnimationPlayerStatus::Playing || Status == EOdysseyAnimationPlayerStatus::Paused;
            const TSharedPtr<FOdysseyPainterEditorAnimationFlipSystem> FlipSystem = mEditor->GetAnimationFlipSystem();
            if (bIsPlayingOrPaused || !FlipSystem->IsFlipping())
            {
                return EOdysseyRenderingFlags::None;
            }

            return FlipSystem->GetRenderFlags();
        }
    );

    iPlayer->SetRenderType(renderType);
    iPlayer->SetRenderFlags(MoveTemp(RenderFlags));
    iPlayer->OnCurrentFrameChanged().AddRaw(this, &FOdysseyPainterEditorAnimationSource::OnCurrentFrameChanged);

    if (!RasterEditPreview)
    {
        RasterEditPreview = MakeShared<FOdysseyRasterEditPreview>(MakeShared<FOdysseyRenderPreview>());
    }
    iPlayer->SetRenderPreview(RasterEditPreview->GetPreview());
}

void
FOdysseyPainterEditorAnimationSource::Inactivate()
{
    RemoveEditedObject(mAnimation);

    InactivatePlayer(GetAnimationPlayer());
    mPlayer->SetAnimation(nullptr);
    IOdysseyRenderingAbility::OnRenderingChangedDelegate().RemoveAll(this);

    FOdysseyPainterEditorSource::Inactivate();

    mEditor = nullptr;
}

void
FOdysseyPainterEditorAnimationSource::InactivatePlayer(UOdysseyAnimationPlayer* iPlayer)
{
    iPlayer->OnCurrentFrameChanged().RemoveAll(this);
    iPlayer->SetRenderType(EOdysseyRenderingType::Render);
    iPlayer->SetRenderFlags(EOdysseyRenderingFlags::None);
    iPlayer->SetRenderPreview(nullptr);
    iPlayer->Stop();
}

UTexture*
FOdysseyPainterEditorAnimationSource::DisplayTexture() const
{
    return GetAnimationPlayer()->GetRenderTarget();
}

UOdysseyAnimation*
FOdysseyPainterEditorAnimationSource::GetAnimation() const
{
    return mAnimation;
}

UOdysseyAnimationLayerStack*
FOdysseyPainterEditorAnimationSource::GetLayerStack() const
{
    if (!mAnimation)
        return nullptr;

    return OdysseyAnimationEditor::GetLayerStack(mAnimation);
}

UOdysseyAnimationPlayer*
FOdysseyPainterEditorAnimationSource::GetAnimationPlayer() const
{
    return mExternalPlayer ? mExternalPlayer : mPlayer;
}

void
FOdysseyPainterEditorAnimationSource::SetExternalPlayer(UOdysseyAnimationPlayer* iPlayer)
{
    if (IsActivated())
    {
        if (mExternalPlayer)
        {
            InactivatePlayer(mExternalPlayer);
        }
        else
        {
            InactivatePlayer(mPlayer);
        }
    }

    mExternalPlayer = iPlayer;

    if (IsActivated())
    {
        if (mExternalPlayer)
        {
            ActivatePlayer(mExternalPlayer);
        }
        else
        {
            ActivatePlayer(mPlayer);
        }
    }
}

FOdysseyMediaProvider
FOdysseyPainterEditorAnimationSource::GetCurrentMediaProvider()
{
    UOdysseyLayerStack* layerStack = GetLayerStack();
    if (!layerStack)
        return FOdysseyMediaProvider();

    UOdysseyAnimationLayer* currentLayer = Cast<UOdysseyAnimationLayer>(layerStack->GetCurrentLayer());
    if (!currentLayer)
        return FOdysseyMediaProvider();

    UOdysseyAnimationPlayer* player = GetAnimationPlayer();
    if (!player)
        return FOdysseyMediaProvider();

    return currentLayer->GetMediaProvider(player->GetCurrentFrame().FrameNumber.Value);
}

//--------------------------------------------------------------------------------------
//------------------------------------------------------------- FGCObject implementation

void
FOdysseyPainterEditorAnimationSource::AddReferencedObjects(FReferenceCollector& Collector)
{
    FOdysseyPainterEditorSource::AddReferencedObjects(Collector);
    //Collector.AddReferencedObject(mTexture);
    Collector.AddReferencedObject(mPlayer);
    Collector.AddReferencedObject(mExternalPlayer);
}

void
FOdysseyPainterEditorAnimationSource::OnCurrentFrameChanged()
{
    UOdysseyAnimationPlayer* player = GetAnimationPlayer();
    if (!player)
        return;

    UOdysseyAnimation* animation = GetAnimation();
    if (!animation)
        return;

    //Preload the new current frame for edition
    const TArray<FOdysseyRenderingCompositionEntry> renderingComposition = animation->GetRenderingComposition(EOdysseyRenderingType::Render, player->GetCurrentFrame().FrameNumber.Value);
    TArray<FGuid> imageRenderingComposition = UE::OdysseyRendering::GetRenderingIds(renderingComposition);
    if ( imageRenderingComposition == mImageRenderingComposition )
        return;

    mImageRenderingComposition = imageRenderingComposition;
    mEditor->SanitizeCurrentTool();
}

//--------------------------------------------------------------------------------------
//----------------------------------------------------------------------- Common Actions

void
FOdysseyPainterEditorAnimationSource::Clear()
{
    FText transactionName = LOCTEXT("actions.clear", "Clear");

    UOdysseyAnimationLayer* currentLayer = Cast<UOdysseyAnimationLayer>(GetLayerStack()->GetCurrentLayer());
    if (!currentLayer)
        return;

    UOdysseyAnimationPlayer* player = GetAnimationPlayer();
    if (!player)
        return;

    TArray<UOdysseyAnimationCell*> selectedCells = OdysseyAnimationCellsSelection::GetSelectedCells(currentLayer);
    if (selectedCells.IsEmpty())
    {

        UOdysseyAnimationCell* cell = currentLayer->GetCellAtFrame(player->GetCurrentFrame().FrameNumber.Value);
        if (!cell)
            return;

        FScopedTransaction ScopedTransaction(transactionName);
        cell->Clear();

        FOdysseyAnimationCurrentFrameMutator currentFrameMutator(player);
        currentFrameMutator.Set(player->GetCurrentFrame().FrameNumber.Value);
        currentFrameMutator.Commit();
    }
    else
    {
        FScopedTransaction ScopedTransaction(transactionName);
        for(UOdysseyAnimationCell* cell : selectedCells)
        {
            cell->Clear();
        }

        FOdysseyAnimationCurrentFrameMutator currentFrameMutator(player);
        currentFrameMutator.Set(selectedCells[0]->GetFrameRange().GetLowerBoundValue());
        currentFrameMutator.Commit();

        OdysseyAnimationCellsSelection::RegisterUndo(selectedCells, selectedCells);
    }
}

void FOdysseyPainterEditorAnimationSource::ClearFromCopyBlock(TSharedPtr<::ULIS::FBlock> iCopyBlock)
{
    if (!iCopyBlock)
        return;

    const FIntRect visibleRect = Odyssey::RasterContentBlocks::FindVisibleRect(*iCopyBlock);
    if (visibleRect.Area() <= 0)
        return;

    FText transactionName = LOCTEXT("actions.cut", "Cut");

    UOdysseyAnimationLayer* currentLayer = Cast<UOdysseyAnimationLayer>(GetLayerStack()->GetCurrentLayer());
    if (!currentLayer)
        return;

    UOdysseyAnimationPlayer* player = GetAnimationPlayer();
    if (!player)
        return;

#if WITH_EDITOR
    FScopedTransaction ScopedTransaction(transactionName);
#endif
    FOdysseyMediaProvider mediaProvider = currentLayer->GetMediaProvider(player->GetCurrentFrame().FrameNumber.Value);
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

            FOdysseyAnimationCurrentFrameMutator currentFrameMutator(player);
            currentFrameMutator.Set(player->GetCurrentFrame().FrameNumber.Value);
            currentFrameMutator.Commit();
        }
    }
}

void FOdysseyPainterEditorAnimationSource::PasteBlockToCurrentLayer(TSharedPtr<::ULIS::FBlock> iBlock)
{
    if (!iBlock)
        return;

    UOdysseyLayerStack* layerStack = GetLayerStack();
    if (!layerStack)
        return;

    UOdysseyAnimationPlayer* player = GetAnimationPlayer();
    if (!player)
        return;

#if WITH_EDITOR
    FScopedTransaction ScopedTransaction(LOCTEXT("actions.paste", "Paste"));
#endif

    UOdysseyLayer* currentLayer = layerStack->GetCurrentLayer();
    if (!currentLayer)
        return;

    FOdysseyMediaProvider mediaProvider = currentLayer->GetMediaProvider(player->GetCurrentFrame().FrameNumber.Value);
    if (mediaProvider.IsLocked())
        return;


    if (mediaProvider.HasMedia<FOdysseyMediaRaster>())
    {
        int width = GetLayerStack()->GetAnimation()->GetWidth();
        int height = GetLayerStack()->GetAnimation()->GetHeight();

        ::ULIS::eFormat format = ::ULIS::Format_BGRA8;
        switch(GetLayerStack()->GetAnimation()->GetFormat())
        {
            case EOdysseyAnimationFormat::BGRA8: format = ::ULIS::Format_BGRA8; break;
            case EOdysseyAnimationFormat::RGBAF: format = ::ULIS::Format_RGBAF; break;
        }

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
FOdysseyPainterEditorAnimationSource::PasteBlockToNewLayer( TSharedPtr<::ULIS::FBlock> iBlock )
{
    if (!iBlock)
        return;

    if (GetCurrentMediaProvider().IsLocked())
        return;

    if (!GetCurrentMediaProvider().HasMedia<FOdysseyMediaRaster>())
        return;

    UOdysseyAnimationPlayer* player = GetAnimationPlayer();
    if (!player)
        return;

#if WITH_EDITOR
    FScopedTransaction ScopedTransaction(LOCTEXT("actions.pasteInNewLayer", "Paste In New Layer"));
#endif
    GetLayerStack()->Modify();

    UOdysseyAnimationLayerImageRaster* layer = Cast< UOdysseyAnimationLayerImageRaster >(GetLayerStack()->AddLayer(UOdysseyAnimationLayerImageRaster::StaticClass()));
    layer->Modify();
    layer->SetCellsOffset(player->GetCurrentFrame().FrameNumber.Value);

    GetLayerStack()->SetCurrentLayer(layer);

    UOdysseyAnimationCellImageRaster* cell = Cast<UOdysseyAnimationCellImageRaster>(layer->AddCell(UOdysseyAnimationCellImageRaster::StaticClass(), player->GetCurrentFrame().FrameNumber.Value));
    cell->Modify();

    FOdysseyMediaProvider mediaProvider = GetLayerStack()->GetCurrentLayer()->GetMediaProvider(player->GetCurrentFrame().FrameNumber.Value);

    if (mediaProvider.HasMedia<FOdysseyMediaRaster>())
    {
        // The new cell is empty: only the area of the pasted pixels is written.
        const FIntRect visibleRect = Odyssey::RasterContentBlocks::FindVisibleRect(*iBlock);
        TArray<TSharedPtr<FOdysseyMediaRaster>> mediasRaster = mediaProvider.GetOrCreateMedias<FOdysseyMediaRaster>();
        for (TSharedPtr<FOdysseyMediaRaster> mediaRaster : mediasRaster)
        {
            TSharedPtr<FOdysseyRasterContent> content = mediaRaster->GetContent();
            if (!content)
                continue;

            Odyssey::RasterContentBlocks::WriteBlock(*content, *iBlock, { visibleRect });
        }
    }

    FOdysseyAnimationCurrentFrameMutator currentFrameMutator(player);
    currentFrameMutator.Set(player->GetCurrentFrame().FrameNumber.Value);
    currentFrameMutator.Commit();
}

bool FOdysseyPainterEditorAnimationSource::IsValid() const
{
    return ( mAnimation != nullptr && mAnimation->IsValidLowLevel() );
}

void
FOdysseyPainterEditorAnimationSource::RecordCurrentFrameUndo() const
{
    UOdysseyAnimationPlayer* player = GetAnimationPlayer();
    if (!player)
        return;

    FOdysseyAnimationCurrentFrameMutator currentFrameMutator(player);
    currentFrameMutator.Set(player->GetCurrentFrame().FrameNumber.Value);
    currentFrameMutator.Commit();
}

void
FOdysseyPainterEditorAnimationSource::OnRenderingChanged(const FOdysseyRenderingChangedEvent& iEvent)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyPainterEditor::OnRenderingChanged);
    if (EnumHasAnyFlags(iEvent.GetFlags(), EOdysseyRenderingChangeFlags::Interactive) || iEvent.GetType() != EOdysseyRenderingChangeType::Composition)
        return;

    UOdysseyAnimation* animation = GetAnimation();
    if (!animation)
        return;

    UOdysseyAnimationPlayer* player = GetAnimationPlayer();
    if (!player)
        return;

    const TArray<FOdysseyRenderingCompositionEntry> renderingComposition = animation->GetRenderingComposition(EOdysseyRenderingType::Render, player->GetCurrentFrame().FrameNumber.Value);
    TArray<FGuid> imageRenderingComposition = UE::OdysseyRendering::GetRenderingIds(renderingComposition);
    if ( imageRenderingComposition == mImageRenderingComposition )
        return;

    mImageRenderingComposition = imageRenderingComposition;

    mEditor->SanitizeCurrentTool();
}

#undef LOCTEXT_NAMESPACE
