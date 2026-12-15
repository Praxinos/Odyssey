// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#include "OdysseyPaintEngine.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

#include "Editor/TransBuffer.h"
#include "Editor/UnrealEdEngine.h"
#include "UnrealEdGlobals.h"

#include "OdysseyBlendMode.h"
#include "OdysseyInvalidTileMap.h"
#include "Editing/OdysseyRasterBlockEdit.h"
#include "Editing/OdysseyRasterEditSession.h"
#include "Editing/OdysseyStrokeEdit.h"
#include "ULISEventBuilder.h"
#include "ULISLoaderModule.h"
#include "ULISUtils.h"

namespace UE::Odyssey::PaintEngine::Private
{
/** Returns how the compose blends the stroke for the blend parameters of a tool, whose opacity is a percentage. */
FOdysseyBlendSettings MakeBlendSettings(const FOdysseyBlendParameters& BlendParameters)
{
    const float Opacity = BlendParameters.GetOpacity() / 100.f;
    const EOdysseyColorBlendMode Color = BlendParameters.GetColorBlendMode();
    const EOdysseyAlphaBlendMode Alpha = BlendParameters.GetAlphaBlendMode();
    return MakeULISCompatibleBlendSettings(Color, Alpha, Opacity);
}
}

FOdysseyPaintEngine::~FOdysseyPaintEngine()
{
    UnbindBeforeRedoUndo();
    ReleaseEdit();
}

FOdysseyPaintEngine::FOdysseyPaintEngine()
    : mIsBeforeUndoBound(false)
{
}

void
FOdysseyPaintEngine::BeginEdit(TSharedRef<FOdysseyRasterBlockEdit> iEdit)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyPaintEngine::BeginEdit);
    //Tools commit their edits explicitly: a previous edit still running, e.g. on another layer, is discarded
    ReleaseEdit();

    const ::ULIS::FBlock& EditedBlock = iEdit->GetBlock().Get();
    const FIntPoint Size(EditedBlock.Width(), EditedBlock.Height());
    const ::ULIS::eFormat Format = EditedBlock.Format();
    CurrentEdit.Emplace<TSharedRef<FOdysseyRasterBlockEdit>>(MoveTemp(iEdit));
    EnsurePaintBlock(Size, Format);
    BindBeforeRedoUndo();
}

void
FOdysseyPaintEngine::BeginEdit(TSharedRef<FOdysseyStrokeEdit> InEdit)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyPaintEngine::BeginStrokeEdit);
    ReleaseEdit();

    const FOdysseyRasterContent::FDescription& Description = InEdit->GetDescription();
    const FIntPoint Size = Description.Size;
    const ::ULIS::eFormat Format = Description.Format;
    CurrentEdit.Emplace<TSharedRef<FOdysseyStrokeEdit>>(MoveTemp(InEdit));
    EnsurePaintBlock(Size, Format);
    BindBeforeRedoUndo();
}

void
FOdysseyPaintEngine::SetMaskBlock(TSharedPtr<::ULIS::FBlock> iMaskBlock)
{
    mMaskBlock = iMaskBlock;
    //The selection may change the mask in place
    if (const TSharedRef<FOdysseyStrokeEdit>* StrokeEdit = CurrentEdit.TryGet<TSharedRef<FOdysseyStrokeEdit>>())
    {
        (*StrokeEdit)->InvalidateEdited();
    }
}

TSharedPtr<::ULIS::FBlock>
FOdysseyPaintEngine::PaintBlock()
{
    return mPaintBlock;
}

bool
FOdysseyPaintEngine::HasEdit() const
{
    return !CurrentEdit.IsType<FEmptyVariantState>();
}

bool
FOdysseyPaintEngine::IsEditing(const FGuid ContentId) const
{
    const FOdysseyRasterEditSession* Session = FindSession();
    return Session && IsEditActive() && Session->GetRenderingId() == ContentId;
}

void
FOdysseyPaintEngine::Update(const FOdysseyBlendParameters& iBlendParameters)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyPaintEngine::Update);
    if (!HasEdit())
    {
        return;
    }

    if (!IsEditActive())
    {
        //The edit ended by itself, e.g. another edit of the content began or the content was undone
        ReleaseEdit();
        return;
    }

    if (const TSharedRef<FOdysseyRasterBlockEdit>* BlockEdit = CurrentEdit.TryGet<TSharedRef<FOdysseyRasterBlockEdit>>())
    {
        UpdateLegacy(**BlockEdit, iBlendParameters);
    }
    else
    {
        const TSharedRef<FOdysseyStrokeEdit> StrokeEdit = CurrentEdit.Get<TSharedRef<FOdysseyStrokeEdit>>();
        UpdateStroke(*StrokeEdit, iBlendParameters);
    }
    mPreviousBlendParameters = iBlendParameters;
}

bool
FOdysseyPaintEngine::Commit(const FOdysseyBlendParameters& iBlendParameters)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyPaintEngine::Commit);
    if (!HasEdit())
    {
        return false;
    }

    if (!IsEditActive())
    {
        ReleaseEdit();
        return false;
    }

    if (const TSharedRef<FOdysseyRasterBlockEdit>* BlockEdit = CurrentEdit.TryGet<TSharedRef<FOdysseyRasterBlockEdit>>())
    {
        const TSharedRef<FOdysseyRasterBlockEdit> Edit = *BlockEdit;
        return CommitLegacy(Edit, iBlendParameters);
    }

    const TSharedRef<FOdysseyStrokeEdit> Edit = CurrentEdit.Get<TSharedRef<FOdysseyStrokeEdit>>();
    return CommitStroke(Edit, iBlendParameters);
}

void
FOdysseyPaintEngine::DiscardStroke()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyPaintEngine::DiscardStroke);
    ClearPaintBlock();
    if (const TSharedRef<FOdysseyRasterBlockEdit>* BlockEdit = CurrentEdit.TryGet<TSharedRef<FOdysseyRasterBlockEdit>>())
    {
        const TArray<FIntRect> EditedRects = (*BlockEdit)->GetEditedRects();
        const TArray<::ULIS::FRectI> EditedULISRects = ::ULISUtils::ToULISRectIs(EditedRects);
        mInvalidRects.Append(EditedULISRects);
    }
    else if (const TSharedRef<FOdysseyStrokeEdit>* StrokeEdit = CurrentEdit.TryGet<TSharedRef<FOdysseyStrokeEdit>>())
    {
        (*StrokeEdit)->InvalidateEdited();
    }
}

void
FOdysseyPaintEngine::EndEdit()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyPaintEngine::EndEdit);
    ReleaseEdit();

    if (mPaintBlock)
    {
        mPaintBlock->OnInvalid(::ULIS::FOnInvalidBlock());
    }

    mPaintBlock = nullptr;
    mInvalidRects.Empty();
}

//static
void
FOdysseyPaintEngine::PaintBlockChanged( const ::ULIS::FBlock* iBlock, const ::ULIS::FRectI* iRects, const uint32 iNumRects, void* iInfo )
{
    FOdysseyPaintEngine* paintEngine = static_cast< FOdysseyPaintEngine* >( iInfo );

    //Remember the changed areas, so that the next call of Update() composes them
    TArray<::ULIS::FRectI> rects(iRects, iNumRects);
    paintEngine->mInvalidRects.Append(rects);
}

void
FOdysseyPaintEngine::EnsurePaintBlock(const FIntPoint Size, const ::ULIS::eFormat Format)
{
    const bool bMatches = mPaintBlock && mPaintBlock->Width() == Size.X && mPaintBlock->Height() == Size.Y && mPaintBlock->Format() == Format;
    if (!bMatches)
    {
        mPaintBlock = MakeShared<::ULIS::FBlock>(Size.X, Size.Y, Format);
        mPaintBlock->OnInvalid(::ULIS::FOnInvalidBlock( &FOdysseyPaintEngine::PaintBlockChanged, static_cast<void*>(this) ));
    }

    //Clear the paintblock before anything
    ClearPaintBlock();
}

void
FOdysseyPaintEngine::ClearPaintBlock()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyPaintEngine::ClearPaintBlock);
    if (!mPaintBlock)
    {
        return;
    }

    ::ULIS::FContext& ctx = IULISLoaderModule::StaticFindOrAddContext(mPaintBlock->Format());

    //Finish any pending operations before clearing the paint block
    ctx.Finish();
    ctx.Clear(*mPaintBlock);
    ctx.Finish();

    mInvalidRects.Empty();
}

const FOdysseyRasterEditSession*
FOdysseyPaintEngine::FindSession() const
{
    if (const TSharedRef<FOdysseyRasterBlockEdit>* BlockEdit = CurrentEdit.TryGet<TSharedRef<FOdysseyRasterBlockEdit>>())
    {
        return &(*BlockEdit)->GetSession();
    }

    if (const TSharedRef<FOdysseyStrokeEdit>* StrokeEdit = CurrentEdit.TryGet<TSharedRef<FOdysseyStrokeEdit>>())
    {
        return &(*StrokeEdit)->GetSession();
    }

    return nullptr;
}

bool
FOdysseyPaintEngine::IsEditActive() const
{
    if (const TSharedRef<FOdysseyRasterBlockEdit>* BlockEdit = CurrentEdit.TryGet<TSharedRef<FOdysseyRasterBlockEdit>>())
    {
        return (*BlockEdit)->IsActive();
    }

    if (const TSharedRef<FOdysseyStrokeEdit>* StrokeEdit = CurrentEdit.TryGet<TSharedRef<FOdysseyStrokeEdit>>())
    {
        return (*StrokeEdit)->IsActive();
    }

    return false;
}

void
FOdysseyPaintEngine::ReleaseEdit()
{
    if (!HasEdit())
    {
        return;
    }

    UnbindBeforeRedoUndo();
    ClearPaintBlock();

    //Out of the engine before the call: ending it notifies the views and the owner
    const TVariant<FEmptyVariantState, TSharedRef<FOdysseyRasterBlockEdit>, TSharedRef<FOdysseyStrokeEdit>> Released = CurrentEdit;
    CurrentEdit.Emplace<FEmptyVariantState>();
    if (const TSharedRef<FOdysseyRasterBlockEdit>* BlockEdit = Released.TryGet<TSharedRef<FOdysseyRasterBlockEdit>>())
    {
        (*BlockEdit)->End();
    }
    else if (const TSharedRef<FOdysseyStrokeEdit>* StrokeEdit = Released.TryGet<TSharedRef<FOdysseyStrokeEdit>>())
    {
        (*StrokeEdit)->End();
    }
}

void
FOdysseyPaintEngine::UpdateLegacy(FOdysseyRasterBlockEdit& BlockEdit, const FOdysseyBlendParameters& BlendParameters)
{
    //If blend parameters are different from the previous one used
    //Force refreshing all edited tiles, instead of just newly edited tiles
    if ( BlendParameters != mPreviousBlendParameters )
    {
        const TArray<FIntRect> EditedRects = BlockEdit.GetEditedRects();
        const TArray<::ULIS::FRectI> EditedULISRects = ::ULISUtils::ToULISRectIs(EditedRects);
        mInvalidRects.Append(EditedULISRects);
    }

    UpdateEditedBlock(BlockEdit, BlendParameters);
}

bool
FOdysseyPaintEngine::UpdateEditedBlock(FOdysseyRasterBlockEdit& BlockEdit, const FOdysseyBlendParameters& iBlendParameters)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyPaintEngine::UpdateEditedBlock);
    const TSharedRef<::ULIS::FBlock>& originalBlock = BlockEdit.GetOriginalBlock();
    const TSharedRef<::ULIS::FBlock>& editedBlock = BlockEdit.GetBlock();

    //Finish any pending operations before updating the blocks
    ::ULIS::FContext& ctx = IULISLoaderModule::StaticFindOrAddContext(editedBlock->Format());
    ctx.Finish();

    if ( mInvalidRects.IsEmpty() )
    {
        return false;
    }

    //Compose whole tiles, as the edit session commits them
    FOdysseyInvalidTileMap tileMap(FOdysseyRasterBlockEdit::TileSize, editedBlock->Width(), editedBlock->Height());
    tileMap.Invalidate(::ULISUtils::ToIntRects(mInvalidRects));
    mInvalidRects.Empty();
    const TArray<FIntRect> invalidRects = tileMap.InvalidRects();
    if (invalidRects.IsEmpty())
    {
        return false;
    }

    ::ULIS::eBlendMode blendMode;
    ::ULIS::eAlphaMode alphaMode;
    ULISUtils::GetULISBlendingModeFromBlendMode(iBlendParameters.GetColorBlendMode(), iBlendParameters.GetAlphaBlendMode(), blendMode, alphaMode);

    TArray<::ULIS::FEvent> eventMask;
    if (mMaskBlock)
    {
        ::ULIS::FEvent eventFilter = FULISEventBuilder().RetainBlock(mMaskBlock).RetainBlock(mPaintBlock).Build();
        ctx.FilterInto(
            []( const ::ULIS::FPixel& iSrcPixel,  ::ULIS::FPixel& iDstPixel, uint64 iNumPixels )
            {
                for (int i = 0; i < iNumPixels; i++, iSrcPixel.Next(), iDstPixel.Next())
                {
                    iDstPixel.SetAlphaF(iDstPixel.AlphaF() * iSrcPixel.GreyF());
                }
            }
            , *mMaskBlock
            , *mPaintBlock
            , ::ULIS::FRectI::Auto
            , ::ULIS::FVec2I(0)
            , ::ULIS::FSchedulePolicy::MultiScanlines
            , 0
            , nullptr
            , &eventFilter
        );
        eventMask.Add(eventFilter);
    }

    for ( const FIntRect& invalidRect : invalidRects )
    {
        const ::ULIS::FRectI rect = ::ULISUtils::ToULISRectI(invalidRect);

        //Restore the original pixels, then blend the stroke over them
        ::ULIS::FEvent copyEvent;
        ctx.Copy(*originalBlock, *editedBlock, rect, rect.Position(), ::ULIS::FSchedulePolicy::AsyncCacheEfficient, eventMask.Num(), eventMask.GetData(), &copyEvent);
        ctx.Blend(*mPaintBlock, *editedBlock, rect, rect.Position(), blendMode, alphaMode, iBlendParameters.GetOpacity() / 100.f, ::ULIS::FSchedulePolicy::AsyncCacheEfficient, 1, &copyEvent, nullptr);
    }
    ctx.Finish();

    BlockEdit.Update(invalidRects);
    return true;
}

void
FOdysseyPaintEngine::UpdateStroke(FOdysseyStrokeEdit& StrokeEdit, const FOdysseyBlendParameters& BlendParameters)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FOdysseyPaintEngine::UpdateStroke);
    MarkStrokeChanges(StrokeEdit, BlendParameters);
    //Tiles left by a previous update are composed too: a large change spreads over a few ticks
    if (!StrokeEdit.HasPendingTiles())
    {
        return;
    }

    const FOdysseyBlendSettings Blend = UE::Odyssey::PaintEngine::Private::MakeBlendSettings(BlendParameters);
    if (StrokeEdit.Compose(*mPaintBlock, mMaskBlock.Get(), Blend))
    {
        return;
    }

    //Composing again would fail the same way at every tick and never show the stroke
    UE_LOGF(LogTemp, Error, "Cannot compose the stroke into the edit of %ls: the edit is released.", *StrokeEdit.GetSession().GetRenderingId().ToString());
    ReleaseEdit();
}

void
FOdysseyPaintEngine::MarkStrokeChanges(FOdysseyStrokeEdit& StrokeEdit, const FOdysseyBlendParameters& BlendParameters)
{
    //The compose reads the stroke and the mask: their pending operations must be finished, and the changed areas known
    const ::ULIS::eFormat StrokeFormat = mPaintBlock->Format();
    ::ULIS::FContext& StrokeContext = IULISLoaderModule::StaticFindOrAddContext(StrokeFormat);
    StrokeContext.Finish();
    if (mMaskBlock)
    {
        const ::ULIS::eFormat MaskFormat = mMaskBlock->Format();
        ::ULIS::FContext& MaskContext = IULISLoaderModule::StaticFindOrAddContext(MaskFormat);
        MaskContext.Finish();
    }

    if (!mInvalidRects.IsEmpty())
    {
        const TArray<FIntRect> ChangedRects = ::ULISUtils::ToIntRects(mInvalidRects);
        mInvalidRects.Empty();
        StrokeEdit.Invalidate(ChangedRects);
    }

    if (BlendParameters != mPreviousBlendParameters)
    {
        StrokeEdit.InvalidateEdited();
    }
}

bool
FOdysseyPaintEngine::CommitLegacy(const TSharedRef<FOdysseyRasterBlockEdit>& BlockEdit, const FOdysseyBlendParameters& BlendParameters)
{
    UpdateLegacy(*BlockEdit, BlendParameters);
    mPreviousBlendParameters = BlendParameters;

    UnbindBeforeRedoUndo();
    ClearPaintBlock();
    //Out of the engine before the call: the commit notifies the owner
    CurrentEdit.Emplace<FEmptyVariantState>();
    return BlockEdit->Commit();
}

bool
FOdysseyPaintEngine::CommitStroke(const TSharedRef<FOdysseyStrokeEdit>& StrokeEdit, const FOdysseyBlendParameters& BlendParameters)
{
    MarkStrokeChanges(*StrokeEdit, BlendParameters);
    mPreviousBlendParameters = BlendParameters;

    UnbindBeforeRedoUndo();
    //As in CommitLegacy()
    CurrentEdit.Emplace<FEmptyVariantState>();
    const FOdysseyBlendSettings Blend = UE::Odyssey::PaintEngine::Private::MakeBlendSettings(BlendParameters);
    //The compose copies what it uploads: the paint block can be cleared after
    const bool bCommitted = StrokeEdit->Commit(*mPaintBlock, mMaskBlock.Get(), Blend);
    ClearPaintBlock();
    return bCommitted;
}

void
FOdysseyPaintEngine::BindBeforeRedoUndo()
{
    if (mIsBeforeUndoBound || !GUnrealEd)
    {
        return;
    }

    UTransBuffer* transBuffer = Cast<UTransBuffer>(GUnrealEd->Trans);
    if ( transBuffer )
    {
        transBuffer->OnBeforeRedoUndo().AddRaw(this, &FOdysseyPaintEngine::OnBeforeRedoUndo);
    }

    mIsBeforeUndoBound = true;
}

void
FOdysseyPaintEngine::UnbindBeforeRedoUndo()
{
    if (!mIsBeforeUndoBound || !GUnrealEd)
    {
        return;
    }

    UTransBuffer* transBuffer = Cast<UTransBuffer>(GUnrealEd->Trans);
    if ( transBuffer )
    {
        transBuffer->OnBeforeRedoUndo().RemoveAll(this);
    }

    mIsBeforeUndoBound = false;
}

void
FOdysseyPaintEngine::OnBeforeRedoUndo( const FTransactionContext& /*TransactionContext*/ )
{
    //The paint block is kept: the tool may still hold it during a stroke
    ReleaseEdit();
}
