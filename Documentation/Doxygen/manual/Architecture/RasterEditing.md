# Raster editing {#architecture-raster-editing}

This page explains how the pixels of a raster layer or cell are read, edited and written, and how a pending edit is
shown before it is committed.

## Glossary

| Term | Class | Meaning |
|---|---|---|
| Content | `FOdysseyRasterContent` | The only access to the pixels of a raster layer or cell. Owned by the layer or cell. |
| Tiled image | `UOdysseyTiledImage` | The storage of the pixels, see @ref architecture-tiled-image. |
| Edit session | `FOdysseyRasterEditSession` | A GPU edit: a canvas-sized render target in the tile format, shown instead of the tiles, then committed into them. |
| Stroke edit | `FOdysseyStrokeEdit` | Front of an edit session for a stroke painted on the CPU: the stroke is composed over the committed tiles on the GPU. Used by the Drawing, Eraser and Primitive Drawing tools. |
| Block edit | `FOdysseyRasterBlockEdit` | Transitional CPU front of an edit session: two CPU blocks (original and working copy). Used by the Paint Bucket, Liquify and Transform tools. |
| Preview | `FOdysseyRasterEditPreview` | Makes the views of a source show the active edit sessions. |
| Media | `FOdysseyMediaRaster` | A weak handle to a content, given to the tools by the layer or cell. |
| Paint engine | `FOdysseyPaintEngine` | Holds the paint block a tool draws its stroke into, and shows and commits it through a stroke edit or a block edit. |

## Content API

`FOdysseyRasterContent` runs on the game thread. Writes are undoable within the caller's transaction, through
`UOdysseyTiledImage::Modify()`.

- `CreateRenderTarget()`, `Read()`, `Write()`, `Clear()`: GPU access through render targets in the tile format.
- `BeginEditSession()`: starts an edit session. At most one session exists per content; beginning another one ends it.
  When the alpha is locked, the session keeps a canvas-sized copy of the original pixels to restore the alpha
  (`EOdysseyEditSessionAlpha::RestoredFromOriginal`), unless the writer keeps the alpha itself (`OwnedByWriter`).
- `IsAlphaLocked()`: true when edits must keep the alpha of the content.
- `BuildRenderFunction()`: the render of the content, without side effect.
- `EnsureImage()`: creates the tiled image, or converts it when the format the owner expects changed
  (sRGB setting of a texture, format of an animation).
- `Odyssey::RasterContentBlocks` (`ReadBlock`, `WriteBlock`, `EditBlock`, `BeginBlockEdit`): transitional CPU helpers,
  in the owner format (8-bit values sRGB encoded when the owner is sRGB).

## Lifecycle of a tool edit

Every tool but Liquify draws on the CPU, into the paint block of its paint engine, which holds the stroke only. The edit
the paint engine paints into decides where the stroke is composed with the content. Liquify writes the working block of
a block edit itself.

### Stroke edit: Drawing, Eraser and Primitive Drawing

The stroke is composed over the committed tiles on the GPU. The content is not read back to the CPU, and no copy of
its original pixels is kept: a locked alpha is kept by the compose itself (`EOdysseyRasterComposeAlpha::KeepBase`).

```
 OnMouseDown   BeginOrKeepEdit(): FOdysseyStrokeEdit::Begin(content)   (begins the edit session: the content is
               rendered into the session target, nothing is read back to the CPU; waits for the GPU)
               PaintEngine.BeginEdit(edit)
 each tick     the brush draws into PaintEngine.PaintBlock()
               PaintEngine.Update(blend): the tiles the stroke changed are marked -> Compose(): the stroke of these
               tiles, and the selection mask when there is one, are uploaded and composed over the committed tiles
               into the session target, without waiting for the GPU -> the preview redraws: the views show the target
 shape commit  FScopedTransaction + PaintEngine.Commit(blend): the tiles still marked are composed, then the edited
               64-pixel tiles are written (Modify) -> undo entry   (waits for the GPU)
 shape abort   PaintEngine.EndEdit(): nothing is written, the views show the tiles again, the paint block is freed
 Unload        PaintEngine.EndEdit(): the same
```

One call to `Compose()` composes a bounded number of tiles: a large change, e.g. of the blend settings, spreads over a
few updates. When a compose fails, the edit ends without writing anything.

### Block edit: Paint Bucket, Liquify and Transform (transitional)

These tools edit through the two CPU blocks of a block edit. Liquify writes the working block itself. Paint Bucket and
Transform draw into the paint block of their paint engine, which composes the original block with the paint block into
the working block:

```
 begin         RasterContentBlocks::BeginBlockEdit(content)   (reads the content into two CPU blocks, waits for the GPU)
               Paint Bucket, Transform: PaintEngine.BeginEdit(edit)
 each change   Liquify writes the working block; Paint Bucket and Transform draw into PaintEngine.PaintBlock(), and
               PaintEngine.Update() or Commit() composes original + paint block -> working block
               -> upload of the changed areas into the session target (waits for the GPU)
               -> the preview redraws: the views show the target
 commit        within a transaction: the edited 64-pixel tiles are written (Modify) -> undo entry   (waits for the GPU)
 abort         nothing is written, the views show the tiles again
```

### Paint engine

`FOdysseyPaintEngine`:

| Function | Effect |
|---|---|
| `BeginEdit(edit)` | Starts painting into a stroke edit or a block edit. A previous edit ends without writing anything. The paint block is cleared, and created again when the size or the format of the content changed. |
| `SetMaskBlock(mask)` | Sets the selection mask. A stroke edit applies it to the whole uncommitted stroke at the next `Update()`; a block edit masks the paint block in place, for the following updates only. |
| `Update(blend)` | Shows the changes of the stroke. A stroke edit composes a bounded number of tiles per call; a block edit composes every changed area. |
| `DiscardStroke()` | Cancels the uncommitted changes; the edit stays active. |
| `Commit(blend)` | Writes the stroke into the content and ends the edit; the paint block is kept for the next stroke. |
| `EndEdit()` | Stops editing completely: cancels the uncommitted changes, ends the edit and frees the paint block. |

An edit that ends by itself (another edit or a write of the same content began) is dropped at the next `Update()` or
`Commit()`. The paint engine ends its edit before an undo or a redo applies.

Tools follow one rule: `Load()` prepares the tool for the current layer or frame, `Unload()` ends the edit and frees it.
Liquify and Transform commit their pending edit before.

## How an edit is shown

```
 FOdysseyRasterEditSession::Begin()  -> registry of active sessions -> OnActiveSessionsChanged
 FOdysseyRasterEditPreview (owned by the texture or animation source)
   -> rebuilds the FOdysseyRenderContext of its FOdysseyRenderPreview: one ContentReplacement per active session
 UOdysseyTextureLayerStack / UOdysseyAnimationPlayer render with that context
   -> the content of the edited node is replaced by the session target (its content transform still applies)
 FOdysseyRasterEditSession::Invalidate(rects) -> the preview redraws these rects only
```

Thumbnails and exports do not use the preview: they show the committed tiles.

## Vector content

`FOdysseyVectorContent` renders the vector scene of a layer or cell into a transient, non-transactional tiled image used
as a render cache. Interactive redraws go through an edit session that is never committed. An undo of a vector change
redraws from the scene (`FOdysseyVectorUndo`).

## Planned evolution

The tools will edit the session render target on the GPU, without CPU blocks. The stroke edit is the first step: the
compose runs on the GPU, the brush still draws into a CPU paint block.
`FOdysseyRasterBlockEdit` and the block edit of the paint engine, `Odyssey::RasterContentBlocks`, the FBlock adapters of
`OdysseyTiledImageBlock.h`, and `EOdysseyEditSessionAlpha::RestoredFromOriginal` with the original pixels of the session
will then go. The paint block and its tile upload (`FOdysseyBlockTileUpload`) go when the brush draws on the GPU.
The code to replace is marked `TODO(GPU-tools)`, see @ref architecture-known-limitations. The CPU paint block of the
stroke edit is not marked.
