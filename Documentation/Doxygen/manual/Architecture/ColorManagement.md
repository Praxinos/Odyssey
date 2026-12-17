# Color management {#architecture-color-management}

## Stored colors

The tiles of a tiled image always hold **linear** colors (see @ref architecture-tiled-image):

| Content | Tile format |
|---|---|
| 8-bit, sRGB (texture with sRGB, BGRA8 animation) | `RGBA16F`, decoded: exact round trip of the bytes |
| 8-bit, linear (texture without sRGB) | `RGBA8` |
| 16-bit or float | `RGBA32F` |

The CPU blocks of the transitional tools (`Odyssey::RasterContentBlocks`) are in the owner format, with 8-bit values
sRGB encoded when the owner is sRGB.

## Blended colors

Layers are blended with **encoded** colors by default, as painting applications do, or with linear colors when asked:

- texture: `UOdysseyTextureLayerStackUserData::bLinearCompositing`;
- animation: `UOdysseyAnimation::bLinearCompositing`. Animations saved before this option are loaded as linear,
  so that they keep their look.

The tiles stay linear in both cases. Each node converts its content when it is rendered
(`IOdysseyTextureRenderingAbility::GetContentColorConversion()`). The conversions of an asset are those of its
`FOdysseyCompositingColors`, built in one place by `Odyssey::Rendering::MakeCompositingColors()`
(`UOdysseyTextureLayerStack::GetCompositingColors()`, `UOdysseyAnimation::GetCompositingColors()`).

The colors go through four states:

| State | Colors | Encoding |
|---|---|---|
| Content | held by a layer or a cell in its tiles | linear |
| Compositing | the layers are blended with | sRGB when the asset displays sRGB colors and blends encoded colors, linear otherwise |
| Source | rendered by the source of the asset once its layers are blended | texture: what the texture stores; animation: linear |
| Displayed | shown to the user | sRGB for an animation or an sRGB texture, linear for a linear texture |

The source is what the asset takes its pixels from: the layer stack of a texture, or the `IOdysseyAnimationSource` of an
animation (its layer stack). A layer or a cell rendered alone is in compositing colors; a render of the source is in
source colors.

| Asset | Compositing | `ContentToCompositing` | `CompositingToSource` | `CompositingToDisplayed` | `SourceToDisplayed` |
|---|---|---|---|---|---|
| Animation | encoded | cells `Encode` | `Decode` (back to linear colors) | `None` | `Encode` |
| Animation | linear | `None` | `None` | `Encode` | `Encode` |
| sRGB texture | encoded | layers `Encode` | `None`: the encoded result is written into the sRGB texture | `None` | `None` |
| sRGB texture | linear | `None` | `Encode` | `Encode` | `None` |
| Linear texture | either | `None` | `None` | `None` | `None` |

The policy also gives the format the layers of a texture are blended in: 32-bit floats for 16-bit and float textures,
16-bit floats for an sRGB texture blended with linear colors, 8 bits otherwise. An animation does not use it.

A render written back into a content uses the inverse conversion of that content (`InverseColorConversion()`),
e.g. a merge or a cross-fade.

The colors displayed to the user, e.g. those the paint bucket compares, are obtained from a render with
`UOdysseyLayerStack::GetDisplayColorConversion()`: `CompositingToDisplayed` for a layer rendered alone,
`SourceToDisplayed` for the whole stack.

## Conversions

`EOdysseyColorConversion` (`None`, `Encode`: linear to sRGB, `Decode`) is applied on the GPU by an OpenColorIO pass
(`FOdysseyColorConversions::Prepare()` then `FOdysseyColorConversionPass::Add()`), with the built-in configuration
`ocio://cg-config-latest` (Linear Rec.709 and sRGB Encoded Rec.709). Blending itself stays in the Odyssey blend shader.

The OpenColorIO shaders are compiled on first use: the first render of a converted content waits for them.

## sRGB setting of a texture

When the sRGB setting of an existing texture changes, `UOdysseyTextureLayerStackUserData::SRGBChangePolicy` tells whether
its raster layers keep their bytes (default: the image looks different) or their colors (the bytes are converted).
The policy is shown in the details view of the texture. Vector layers always keep their bytes.
