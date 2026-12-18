# Rendering {#architecture-rendering}

Textures layers, layer stacks, animations, layers and cells are render nodes: they implement
`IOdysseyTextureRenderingAbility`. A render request is described by an `FOdysseyRenderContext`.

## Render function of a node

`IOdysseyTextureRenderingAbility::BuildRenderFunction()` runs on the game thread and builds a render function, run later
in a render graph on the render thread. A node provides up to three parts, and the base class does the rest:

| Part | Function of the node | Example |
|---|---|---|
| Underlay | `BuildUnderlayRenderFunction()`, optional | the lighttable of an animation layer, shown under it |
| Content | `BuildContentRenderFunction()` | the tiles of a raster layer, the children of a folder, the cell an animation layer shows |
| Overlay | `BuildOverlayRenderFunction()`, optional | the lighttable of an animation layer, shown above it |

For each node, in order:

```
 1. Filter                  the context may skip the node
 2. RenderReplacement       replaces the whole render of the node: its underlay, its content and its overlay
 3. ContentReplacement      replaces the content of the node (rendered with GetContentTransform())
 4. ContentDecorator        wraps the content render, even when the node has no content
 5. color conversion        GetContentColorConversion() of the node, non-composite nodes only (see @ref architecture-color-management)
 6. composition             the underlay, the content and the overlay, each one over the previous ones
 7. RenderDecorator         wraps the whole render of the node
```

```mermaid
flowchart TD
    Filter{"Filter accepts the node?"} -- no --> Nothing["Nothing is rendered"]
    Filter -- yes --> Whole{"RenderReplacement?"}
    Whole -- yes --> Replaced["Whole render replaced"] --> RenderDecorator
    Whole -- no --> ContentChoice{"ContentReplacement?"}
    ContentChoice -- yes --> Replacement["Replacement, with the content transform"] --> ContentDecorator
    ContentChoice -- no --> Content["BuildContentRenderFunction()"] --> ContentDecorator
    ContentDecorator["ContentDecorator"] --> Color["Color conversion (non-composite nodes)"] --> Composition
    Underlay["BuildUnderlayRenderFunction()"] --> Composition
    Overlay["BuildOverlayRenderFunction()"] --> Composition
    Composition["Underlay, content, overlay"] --> RenderDecorator["RenderDecorator"] --> Function["Render function"]
```

Steps 2, 3, 4 and 7 come from the `FOdysseyRenderOverride` registered in the context for the rendering id of the node;
step 5 comes from the node itself. When RenderReplacement is set, steps 3 to 6 are skipped.

- The underlay and the overlay are drawn even when the node has no content, and the content overrides leave them as they are.
- The three parts are blended normally at full opacity. A node without underlay and overlay renders its content directly,
  without an intermediate texture.
- A node is composite when `BuildsCompositeContent()` is true: every `UOdysseyLayer` (a texture layer only when it can have
  children), whose content is the blend of its children. A layer stack is not composite: its output is converted as a whole.

## FOdysseyRenderContext

- `Overrides`: one `FOdysseyRenderOverride` per rendering id. The edit sessions use `ContentReplacement`
  (see @ref architecture-raster-editing); the other callbacks are extension points of the API.
- `Filter`, which may skip nodes, and `Type`: the `EOdysseyRenderingType` of the request (`Render` by default, `Editor`
  to show what an editor shows). The type of a render comes from its request only.
- `Flags`: the `EOdysseyRenderingFlags` options of the request, whatever its type (`None` by default, `OutOfPegs` to render the
  cells with their out of pegs transform). The keys of a lighttable are rendered without `OutOfPegs`: their transform is
  applied when they are drawn.
- Extensions, cloned with the context and found by type: `FindOrAddExtension<T>()`, where `T` derives from
  `IOdysseyRenderContextExtension` and defines `static FName TypeName()`.
  - `FOdysseyAnimationRenderContext`: the frame to render. `FOdysseyAnimationRenderContext::MakeForFrame(Frame)` builds a
    context for one animation frame.
  - `FOdysseyLayerStackRenderContext`: overrides of the properties of layers (visibility, opacity, blending, lighttable)
    for one request, without changing the layers.

The lighttable keys of an animation layer are rendered with the overrides of the request: a cell that has an override
is rendered with it wherever it is shown, as the current cell or as a lighttable key.

### Rendering something else than the asset

A request changes what is rendered without changing the asset. Each override is found by the rendering id of its node:

```cpp
FOdysseyRenderContext Context;

// Render a layer hidden, and another one at half opacity.
FOdysseyLayerStackRenderContext& LayerStackContext = Context.FindOrAddExtension<FOdysseyLayerStackRenderContext>();
LayerStackContext.Overrides.FindOrAdd(HiddenLayer->GetRenderingId()).bVisible = false;
LayerStackContext.Overrides.FindOrAdd(DimmedLayer->GetRenderingId()).Opacity = 0.5f;

// Replace the content of a raster layer or cell by another render.
Context.Overrides.FindOrAdd(RasterLayer->GetRenderingId()).ContentReplacement = MyRenderFunction;

LayerStack->Render_GameThread(RenderTarget, Context);
```

`Render_GameThread()` and `RenderAndResize_GameThread()` always take a request: a default `FOdysseyRenderContext()` renders the
asset as it is. `RenderAndResize_GameThread()` renders the same way, then scales the render down with mipmaps, e.g. for a thumbnail.

## Previews

An `FOdysseyRenderPreview` is a view-local render context, with an `OnInvalidated(rects)` delegate.
`UOdysseyTextureLayerStack::SetRenderPreview()` and `UOdysseyAnimationPlayer::SetRenderPreview()` make a view render
with it. The painter editor sources give them the preview of their `FOdysseyRasterEditPreview`.
