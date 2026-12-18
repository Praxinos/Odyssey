# Known limitations {#architecture-known-limitations}

Keep this page up to date when a limitation is removed or found.

## Transitional CPU editing

The Paint Bucket, Liquify and Transform tools, the selection mask, the clear of a selection, the imports and the
creation of an animation still edit CPU blocks (`FOdysseyRasterBlockEdit`, `Odyssey::RasterContentBlocks`). The Drawing,
Eraser and Primitive Drawing tools compose their stroke on the GPU (`FOdysseyStrokeEdit`), but their brush still draws
into a CPU paint block. Each code site to replace by an edit of the session render target on the GPU is marked with
`TODO(GPU-tools)`, except the CPU paint block of the stroke edit:

```
git grep -n "TODO(GPU-tools)" -- Source
```

Consequences until then:
- each fill, liquify stroke or transform reads the whole content back from the GPU and holds two canvas-sized CPU
  blocks, plus the canvas-sized paint block of the tool for Paint Bucket and Transform: RAM use and a short wait at its
  beginning on very large canvases;
- the Drawing, Eraser and Primitive Drawing tools hold a canvas-sized CPU paint block; the stroke, and the selection
  mask when there is one, are uploaded to the GPU for each tile composed;
- the selection mask is kept twice: in a tiled image (undo) and in a canvas-sized CPU block read by the tools;
- each change of a block edit uploads the changed tiles of the working block and waits for the GPU
  (`FlushRenderingCommands()` in `CopyBlockToRenderTarget()`);
- the final texture of a texture layer stack is read back to the CPU at each update (`FOdysseyTexture2DUpdater::UpdateDisplayedPixels`). Its texture
  source is only written at some moments (property change, save, deactivation): an `UpdateResource()` called meanwhile
  rebuilds the texture from older pixels.

## Raster content writes

`FOdysseyRasterContent::Write()`, `Odyssey::RasterContentBlocks::WriteBlock()` and each stroke
(`FOdysseyStrokeEdit::Begin()`) begin a canvas-sized edit session, even to write a small area (paste, clear of a
selection, import, short stroke): the session renders the whole content into a canvas-sized render target and waits for
the GPU.

## Tile manager

- Tiles are never released during an editor session: the tiles of previous versions (kept for undo), of deleted layers
  and of closed assets stay in the tile table, and the session disk file only grows. The disk file is deleted on exit.
- The first conversion of colors waits for the compilation of the OpenColorIO shaders (no asynchronous warm-up).
- `UOdysseyTiledImage::Serialize()` waits for the readback of pending tiles when saving.
- Loading is not lazy: `UOdysseyTiledImage::Serialize()` reads every compressed tile of the asset into RAM, then copies
  them into the session disk file. The peak RAM at load is the compressed size of the asset, until the next tick evicts.
- The raw-tile RAM budget can be exceeded until tiles are written to disk (`EvictUncompressed` skips tiles not yet cached).
- The GPU tile budget (`MaxGPUSize`, 256 MB by default) is soft: it is exceeded until the next maintenance pass, and a
  frame whose visible tiles do not fit uploads them again at every render.

## Animation memory (inherited from odyssey-dev-5.8)

- A palette or a brush texture edited while an animation is not loaded leaves the saved images of its vector cells
  wrong, and nothing detects it: the Refresh Animation Images action of the asset renders them again at the next save
  (see @ref architecture-animation-frames).
- Picking a color of a palette, or switching the vector edit mode, redraws vector cells that did not change: the next
  save renders their images again.
- The save renders the changed images synchronously, on the game thread.
- Each `UOdysseyAnimationPlayer` owns a canvas-sized `RGBA16F` render target with mips (about 171 MB at 4096 x 4096),
  one per animation component and per painter editor source.
- An animation component that comes back on screen shows the image it showed when it left for a few frames: the
  engine tells a component it was drawn one frame late or more, and later still while its occlusion is unknown. A
  component spawned in view starts on its first image for the same reason.
- A player suspended off screen keeps its render target and the images its stream holds.
- A render target taken from the player of a component and shown elsewhere (widget, other material) is not updated
  while the component is off screen, unless the Off Screen Behaviour of the component is Update.
- An animation component only seen through a scene capture that keeps no view state (`bCaptureEveryFrame` and
  `bAlwaysPersistRenderingState` both off) is never told it is on screen, and its player stays suspended: set its Off
  Screen Behaviour to Update.

## Behaviors to know

- A change of the selection during a transform discards the transform.
