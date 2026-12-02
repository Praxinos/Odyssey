// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2019

#pragma once

#include "CoreMinimal.h"
#include "Misc/ITransaction.h"
#include "Misc/TVariant.h"

#include "OdysseyBlendParameters.h"

#include <ULIS>

class FOdysseyRasterBlockEdit;
class FOdysseyRasterEditSession;
class FOdysseyStrokeEdit;

/**
 * Paints strokes into an edit of a raster content.
 *
 * Tools draw into the paint block, which holds the stroke only, in the format of the owner: 8-bit values are sRGB encoded
 * for sRGB textures and 8-bit animations, floats are linear. Update() shows the areas the stroke changed through the edit
 * session; Commit() writes the stroke into the content.
 *
 * Lifecycle:
 * - BeginEdit(): starts painting into an edit of a content.
 * - DiscardStroke(): cancels the uncommitted changes; the edit stays active.
 * - Commit(): writes the stroke into the content (undoable) and ends the edit; the paint block is kept for the next stroke.
 * - EndEdit(): stops editing completely: cancels the uncommitted changes, ends the edit and frees the paint block.
 *   Tools call it when they are unloaded.
 * An edit that ends by itself (another edit of the content began, undo or redo) is discarded at the next Update().
 * Undo and redo end the edit before they apply. Commit() is undoable within the transaction of the caller. Game thread only.
 *
 * Transitional: the edit is a stroke edit, composed on the GPU (Drawing, Eraser, Primitive), or a block edit, composed on
 * the CPU (Transform, Bucket). TODO(GPU-tools): the block edit goes with G5 and G7.
 */
class ODYSSEYPAINTEREDITOR_API FOdysseyPaintEngine
{
public:
    /** Ends the edit, if any. */
    virtual ~FOdysseyPaintEngine();

    FOdysseyPaintEngine();

public:
    /**
     * Starts painting into a block edit, composed on the CPU. A previous edit, if any, ends without writing anything: tools
     * commit their edits explicitly. The paint block is cleared, and sized and formatted as the edited block.
     */
    void BeginEdit(TSharedRef<FOdysseyRasterBlockEdit> iEdit);

    /**
     * Starts painting into a stroke edit, composed on the GPU over the committed tiles. A previous edit, if any, ends without
     * writing anything. The paint block is cleared, and sized and formatted as the content the edit describes; nothing is read.
     */
    void BeginEdit(TSharedRef<FOdysseyStrokeEdit> InEdit);

    /**
     * Sets the selection mask: only its selected pixels are painted. Null paints everywhere.
     * The mask is a canvas-sized grey float block, 1 for selected pixels, which the selection may change in place before calling
     * this again. A stroke edit masks the whole uncommitted stroke again at the next Update() and leaves the paint block
     * unmasked; a block edit masks the paint block in place, so only the following updates use the new mask.
     */
    void SetMaskBlock(TSharedPtr<::ULIS::FBlock> iMaskBlock);

    /** Returns the block tools draw the stroke into; null before the first edit and after EndEdit(). */
    TSharedPtr<::ULIS::FBlock> PaintBlock();

    /** Returns true from BeginEdit() until the edit is committed or released, including an edit that ended by itself. */
    bool HasEdit() const;

    /** Returns true when the edit is active and edits the content of a given rendering id. */
    bool IsEditing(FGuid ContentId) const;

    /**
     * Shows the stroke through the edit session, for the areas it changed since the previous update; when the blend parameters
     * changed, for every edited area.
     * A stroke edit composes a bounded number of tiles per call, so that a large change spreads over a few ticks; it is released
     * when a compose fails. A block edit composes every changed area.
     * When the edit ended by itself, e.g. another edit of the content began, the stroke is discarded.
     */
    void Update(const FOdysseyBlendParameters& iBlendParameters);

    /**
     * Shows every change of the stroke, then writes the edit into the content, undoable within a transaction, and stops painting
     * into it.
     * @return False when nothing was committed.
     */
    bool Commit(const FOdysseyBlendParameters& iBlendParameters);

    /** Cancels the uncommitted changes and keeps the edit: the next update shows the original pixels again, e.g. to draw the stroke again. */
    void DiscardStroke();

    /** Stops editing completely: cancels the uncommitted changes, ends the edit (the views show the content again) and frees the paint block. */
    void EndEdit();

private:
    static void PaintBlockChanged( const ::ULIS::FBlock* iBlock, const ::ULIS::FRectI* iRects, const uint32 iNumRects, void* iInfo );

    /** Creates the paint block when missing or of another size or format, and clears it. */
    void EnsurePaintBlock(FIntPoint Size, ::ULIS::eFormat Format);

    void ClearPaintBlock();

    /** Returns the session of the edit; null without edit. */
    const FOdysseyRasterEditSession* FindSession() const;

    /** Returns true when the edit is active. */
    bool IsEditActive() const;

    /** Ends the edit without writing it and keeps the paint block, which tools may still hold during a stroke. */
    void ReleaseEdit();

    /** Composes the original pixels of a block edit with the stroke, for the invalid areas and, when the blend changed, every edited area. */
    void UpdateLegacy(FOdysseyRasterBlockEdit& BlockEdit, const FOdysseyBlendParameters& BlendParameters);

    /** Composes the original pixels with the stroke into the working block, for the invalid areas. */
    bool UpdateEditedBlock(FOdysseyRasterBlockEdit& BlockEdit, const FOdysseyBlendParameters& iBlendParameters);

    /** Marks the changes of the stroke, then composes the marked tiles of a stroke edit; releases the edit when the compose fails. */
    void UpdateStroke(FOdysseyStrokeEdit& StrokeEdit, const FOdysseyBlendParameters& BlendParameters);

    /**
     * Marks the tiles of a stroke edit to compose: the areas of the paint block changed since the previous update, and every
     * edited tile when the blend parameters changed. Finishes the pending ULIS operations on the stroke and the mask first.
     */
    void MarkStrokeChanges(FOdysseyStrokeEdit& StrokeEdit, const FOdysseyBlendParameters& BlendParameters);

    /** Updates a block edit, then writes it into the content. */
    bool CommitLegacy(const TSharedRef<FOdysseyRasterBlockEdit>& BlockEdit, const FOdysseyBlendParameters& BlendParameters);

    /** Composes every change of the stroke into a stroke edit, then writes it into the content; the paint block is cleared after. */
    bool CommitStroke(const TSharedRef<FOdysseyStrokeEdit>& StrokeEdit, const FOdysseyBlendParameters& BlendParameters);

    void BindBeforeRedoUndo();
    void UnbindBeforeRedoUndo();
    void OnBeforeRedoUndo( const FTransactionContext& TransactionContext );

private:
    /** The edit painted into, of either backend; empty before BeginEdit() and once committed or released. */
    TVariant<FEmptyVariantState, TSharedRef<FOdysseyRasterBlockEdit>, TSharedRef<FOdysseyStrokeEdit>> CurrentEdit;

    /** The stroke only, as large as the edited content. */
    TSharedPtr<::ULIS::FBlock> mPaintBlock;
    TSharedPtr<::ULIS::FBlock> mMaskBlock;

    FOdysseyBlendParameters mPreviousBlendParameters;

    /** The areas of the paint block changed since the previous update. */
    TArray<::ULIS::FRectI> mInvalidRects;
    bool mIsBeforeUndoBound;
};
