# Tiled images {#architecture-tiled-image}

Raster layers, raster cells and the render cache of vector layers and cells store their pixels in a `UOdysseyTiledImage`.
Only the tiles holding pixels exist, and their data is shared, compressed and evicted by the `FOdysseyTileManager`,
so that large canvases and long animations do not keep one texture per layer or cell in memory.

## UOdysseyTiledImage

- A map from tile coordinate (pixel position / tile size) to an `FOdysseyTileId`. A missing tile is transparent.
- Square tiles of 64 pixels, in one `EOdysseyTiledImageFormat`: `RGBA8`, `RGBA16F` or `RGBA32F`.
- **Tiles hold linear colors.** 8-bit sRGB content is decoded and stored in `RGBA16F`, an exact round trip;
  8-bit linear content is stored in `RGBA8`; 16-bit and float content in `RGBA32F`.
- **A tile whose alpha is 0 everywhere is empty**: it is dropped, whatever its RGB values.
- Writing: `CopyFromTexture()` and `CopyFromPixels()` replace the tiles a rect touches, from a texture or from CPU pixels;
  `ReplaceTilesFromPixels()` creates whole tiles on the CPU, to create or migrate content. Reading: `BuildRenderFunction()` (game thread) returns a
  function that draws the tiles of a rect in a render graph (render thread); `Render()` wraps it in its own render command.
- `CreateRenderTarget()` creates a render target in the tile pixel format, so that a round trip involves no conversion.
- The pixels can be any size: they are not bound to the canvas. A shrunk canvas keeps the pixels outside it.

### Undo and persistence

```
 change:  Modify()  ->  the transaction records the map of tile ids (the tile data is immutable)
          CopyFromTexture() / CopyFromPixels() / RemoveAllTiles()  ->  new ids
 undo:    the transaction restores the previous ids  ->  PostEditUndo()  ->  OnTilesRestored (also on redo)
 save:    Serialize() writes the compressed data and hash of each tile (waits for pending readbacks)
 load:    Serialize() creates the tiles from their compressed data, decompressed on first use
```

The tile map is `Transient`: the ids are only valid during an editor session.
No `FChange` is needed: undo goes through `UObject::Modify()` of the tiled image.

## FOdysseyTileManager

The singleton, created and destroyed by the `OdysseyImaging` module, holds every tile of the editor session.
It is a facade over the components of `Private/TileManager/`:

- `FOdysseyTileTable`: the tile slots; an expired id, whose version was found empty, finds nothing.
- `FOdysseyTile`: one version of a tile, and its readback.
- `FOdysseyTileData`: the pixels of one content: uncompressed and compressed buffers, compression, disk cache.
- `FOdysseyTileDataStore`: one tile data per content hash, so that duplicated cells and layers cost almost nothing.
- `FOdysseyTileResidency` and `FOdysseyTileDataEviction`: the LRU order of the buffers in RAM, and the buffers that
  leave it.
- `FOdysseyTileGPUCache`: the most recently used tile textures within MaxGPUSize, repacked into cache pages;
  the uploads are batched.
- `FOdysseyTileReader`: tile id -> GPU texture.
- `FOdysseyTileWriter`: write source -> new tile versions, and their readbacks.
- `FOdysseyTileWriteSource`: what a write draws from: the resource of a texture, or CPU pixels uploaded into a texture
  that only the render graph of the write holds (`Odyssey::TextureUpload`), so that no texture outlives the write.
- `Odyssey::TilePixels`: cutting CPU pixels into tile buffers, and the empty test.
- Shared types: `FOdysseyTileManagerStats`, `FOdysseyTileAtlasTexture`, `FOdysseyTileTextureHandle`,
  `FOdysseyTileServices` and `OdysseyTileWriteTypes.h`.

```
 CopyFromTexture / CopyFromPixels (game thread)
   -> CreateOrUpdateTiles -> writer (render graph): draw the source into a GPU atlas, test the empty tiles,
      enqueue a readback
 Tick (game thread)
   -> writer PollReadbacks: a ready readback is processed by a render command: empty tile -> slot freed;
      otherwise hash -> data store -> FOdysseyTileData (uncompressed, in RAM); the creation texture goes to the GPU cache
   -> compress on the thread pool -> append to the session disk file
   -> EvictTiles (LRU): uncompressed buffers above MaxUncompressedSize, then compressed buffers above MaxCompressedSize
      once they are on disk; a buffer is reloaded (decompressed, or read from disk) when needed
 BuildRenderFunction / GetTileTextures
   -> reader: pending creation texture, or GPU cache hit, or GPU cache UploadBatch, then Maintain
```

- The budgets are per-user editor settings: *Editor Preferences > Plugins > Odyssey - Tile Manager*
  (`UOdysseyTileManagerSettings`, sizes in MB of 10^6 bytes).
- The session directory is under `Saved/Temp/OdysseyTileManager`, deleted on exit; the directories of crashed sessions
  are deleted by the next session (`FOdysseyTileDiskCacheDirectory`).
- `UOdysseyTileManagerBlueprintLibrary` gives Blueprint access to the statistics and to `EvictAllTiles`, for diagnostics.

Each component documents its threads and its lock; the facade, `OdysseyTileManager.h`, documents the global lock order.

## Bridge with CPU blocks (transitional)

`Odyssey::TiledImage::CopyFromBlock()`, `CopyToBlock()` and `CopyBlockToRenderTarget()` (`OdysseyTiledImageBlock.h`)
convert between `ULIS::FBlock` and tiles. They exist while tools edit CPU blocks, see @ref architecture-raster-editing.

The stroke edit sends the tiles of its stroke and mask blocks to the GPU with `FOdysseyBlockTileUpload`, and reads the
committed tiles it composes over with `UOdysseyTiledImage::BuildAtlasRenderFunction()`. The upload exists while the brush
draws into a CPU paint block.
