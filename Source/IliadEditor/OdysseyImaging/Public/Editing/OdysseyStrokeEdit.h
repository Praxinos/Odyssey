// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"
#include "Misc/NotNull.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "OdysseyBlendMode.h"
#include "OdysseyRasterComposePass.h"
#include "OdysseyRasterContent.h"

#include <ULIS>

class FOdysseyRasterEditSession;
class UOdysseyTiledImage;

/**
 * Composes on the GPU a stroke painted on the CPU into an edit of a raster content, from its beginning to its commit.
 * The stroke is blended as stored: 8-bit sRGB encoded colors are blended in the encoded space, as a blend of the block would.
 * Game thread only. Only Begin() and Commit() wait for the GPU.
 */
class ODYSSEYIMAGING_API FOdysseyStrokeEdit
{
public:
    /** Ends the edit, if not committed or ended yet. */
    ~FOdysseyStrokeEdit();

    /**
     * Use Begin().
     * @param InSession The session showing the edit.
     * @param InImage The image holding the committed tiles.
     * @param InDescription The content the owner expects, which the stroke blocks follow.
     * @param InAlpha How the compose treats the alpha of the committed tiles.
     */
    FOdysseyStrokeEdit(TSharedRef<FOdysseyRasterEditSession> InSession, TNotNull<UOdysseyTiledImage*> InImage,
        const FOdysseyRasterContent::FDescription& InDescription, EOdysseyRasterComposeAlpha InAlpha);

    FOdysseyStrokeEdit(const FOdysseyStrokeEdit&) = delete;
    FOdysseyStrokeEdit& operator=(const FOdysseyStrokeEdit&) = delete;

    /**
     * Begins a stroke edit of a content; ends the active edit of the content, if any.
     * @return Null when the owner cannot hold content or the rendering is unavailable.
     */
    static TSharedPtr<FOdysseyStrokeEdit> Begin(FOdysseyRasterContent& Content);

public:
    /** Returns the description of the content the stroke blocks must follow. */
    const FOdysseyRasterContent::FDescription& GetDescription() const;

    /** Returns the session showing the edit. */
    const FOdysseyRasterEditSession& GetSession() const;

    /** Returns false once committed or ended, e.g. when another edit of the content began or the content was undone. */
    bool IsActive() const;

    /**
     * Marks areas the stroke changed: their tiles are composed by the next calls to Compose().
     * @param PixelRects The changed areas, in content pixels; clipped to the canvas.
     */
    void Invalidate(TConstArrayView<FIntRect> PixelRects);

    /** Marks every tile edited since the beginning, e.g. when the blend settings, the mask or the whole stroke changed. */
    void InvalidateEdited();

    /** Returns true when marked tiles wait for Compose(). */
    bool HasPendingTiles() const;

    /**
     * Composes marked tiles into the target of the session, which the views show, without waiting for the GPU. A call composes
     * a bounded number of tiles, so that a large change spreads over a few calls; the others stay marked.
     * The ULIS context of the format of the blocks must have finished its work on them.
     * @param Stroke The stroke alone, of the canvas size and the format of the content, in straight alpha.
     * @param Mask The selection, a grey float block of the canvas size scaling the alpha of the stroke; null for none.
     * @param Blend How the stroke is blended over the committed tiles.
     * @return False when the edit ended, a block does not follow the content or a compose failed; marked tiles are kept then.
     */
    bool Compose(const ::ULIS::FBlock& Stroke, const ::ULIS::FBlock* Mask, FOdysseyBlendSettings Blend);

    /**
     * Composes every marked tile, then writes every edited tile into the content, undoable within a transaction, and ends the edit.
     * Takes the arguments of Compose().
     * @return False when nothing was edited, the edit already ended, a block does not follow the content or a compose failed;
     *         the edit is ended anyway.
     */
    bool Commit(const ::ULIS::FBlock& Stroke, const ::ULIS::FBlock* Mask, FOdysseyBlendSettings Blend);

    /** Ends the edit: the stroke is discarded and the views show the content again. */
    void End();

private:
    /** Returns true when the blocks follow the content; logs why not otherwise. */
    bool AcceptsBlocks(const ::ULIS::FBlock& Stroke, const ::ULIS::FBlock* Mask) const;

    /** Composes up to MaxTiles marked tiles; returns false when they cannot be composed, the failed ones staying marked. */
    bool ComposePendingTiles(const ::ULIS::FBlock& Stroke, const ::ULIS::FBlock* Mask, FOdysseyBlendSettings Blend, int32 MaxTiles);

    /** Marks tiles for Compose(), each once. */
    void MarkTiles(TConstArrayView<FIntPoint> TileCoords);

    /** Removes up to MaxTiles marked tiles, oldest first. */
    TArray<FIntPoint> TakePendingTiles(int32 MaxTiles);

    /**
     * Enqueues the compose of one batch of tiles into the target, and tells the views they changed.
     * @return False when the image or the target is gone, or the blocks cannot be uploaded.
     */
    bool ComposeBatch(TConstArrayView<FIntPoint> TileCoords, const ::ULIS::FBlock& Stroke, const ::ULIS::FBlock* Mask, FOdysseyBlendSettings Blend);

private:
    /** The session showing the edit; its tile map holds the edited tiles. */
    TSharedRef<FOdysseyRasterEditSession> Session;
    /** The image holding the committed tiles, the base of the compose. */
    TWeakObjectPtr<UOdysseyTiledImage> Image;
    /** The content the stroke blocks follow, captured at the beginning. */
    FOdysseyRasterContent::FDescription Description;
    /** How the composed colors are stored, from the format of the content. */
    EOdysseyRasterComposeEncoding Encoding;
    /** Whether the compose keeps the alpha of the committed tiles. */
    EOdysseyRasterComposeAlpha Alpha;
    /** The size of the tiles of the image, in pixels. */
    int32 TileSize;
    /** The marked tiles waiting for Compose(), oldest first. */
    TArray<FIntPoint> PendingTiles;
    /** The tiles of PendingTiles, so that a tile is marked once. */
    TSet<FIntPoint> PendingTileSet;
};
