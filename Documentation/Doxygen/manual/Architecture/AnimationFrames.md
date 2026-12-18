# Animation frames {#architecture-animation-frames}

A cooked animation plays images, not layers. `UOdysseyAnimation` keeps these images beside its editable content:
the editor saves keep them up to date, the cook compresses them, and a reader of a cooked animation streams them.

## Images and runs

- A **run** is a series of consecutive frames showing one image (`FOdysseyAnimationRun`, `FOdysseyAnimationRunTable`).
- An **image** holds the BGRA8 sRGB pixels of one distinct render, once (`FOdysseyAnimationImage`). Runs that render
  the same pixels share one image (`FOdysseyAnimationImageSet`).
- An image is **up to date** when its pixels are those its content renders, and **dirty** when they may differ
  (`EOdysseyAnimationImageState`). The state is saved with the image.
- The pixels are editor-only bulk data loaded on demand: the editor keeps no frame texture.
- An image tells whether one of its pixels is not opaque (`FOdysseyAnimationImage::HasAlpha()`). This is found once,
  when the image is created from its pixels by a save or by the migration of a frame texture, and saved with the
  image: reading it loads no pixels.

## How the editor knows an image is up to date

Each node of the editable content has a session-only id and a revision (`IOdysseyRenderingAbility`). The list of
nodes a frame is rendered from, with their revisions, is its rendering composition. A node that shows several nodes,
such as a folder, lists itself before and after them: the list also tells how the nodes are grouped.

A node announces its changes with `IOdysseyRenderingAbility::RenderingChanged()`, as one of two types
(`EOdysseyRenderingChangeType`):

- `Pixels`: what the node itself draws changed, e.g. a painted cell or the opacity of a layer. The node takes a new
  revision, unless the change is editor-only, so every frame listing it has a new composition.
- `Composition`: the nodes a frame shows changed, e.g. the exposure of a cell, the offset of the cells of a layer,
  a moved or hidden layer. The revisions are kept: the composition of each frame tells the change by the nodes it
  lists.

A vector layer whose cells change also announces a `Pixels` change of itself: an inbetween cell is drawn from its
neighbours, which a frame showing it does not list.

The images follow the compositions:

- Each image records, for the session, the compositions known to render it: its **references**.
- A run whose composition equals a reference of an up to date image of the right size reuses this image. Any other run
  is to be rendered.
- `FOdysseyAnimationImageSet::FindChangedRuns()` is the only place that compares. It reports each run with a status
  (`EOdysseyAnimationRunImageStatus`), and the save and the cook each apply their own policy to it.

Ids and revisions are not saved. When an animation is loaded, `UOdysseyAnimation::PostLoad()` therefore
**initializes the references** of the loaded images (`FOdysseyAnimationImageSet::InitializeReferencesFromRuns()`):
each run records the composition its frames have at that moment as a reference of its image. This is valid because the content is then the one the images were saved with.

- The initialization runs after the `PostLoad` of every object of the content: vector cells redraw, and so revise, in theirs.
- Dirty images, runs whose frames do not share one composition, and runs saved for another frame range get no reference.
- Images saved by another renderer (`FOdysseyFrameRendererVersion`) load dirty.

## Save

`UOdysseyAnimation::PreSave()` renders the runs that reuse no image (`FOdysseyAnimationImageRenderer`), then
`FOdysseyAnimationImageSet::UpdateRuns()` gives each run its image and writes the runs.

| Save | Changed run |
|---|---|
| Editor save or autosave with a GPU | Rendered; its image is up to date |
| Procedural save, save without a GPU, failed readback | Keeps its previous pixels; its image is dirty |
| Any save of an animation without editable content (no `IOdysseyAnimationSource`) | Images and runs are left as they are |

An image two runs share is dirty for both. A save of an unchanged animation renders nothing, including the first
save after a load.

## Cook

`UOdysseyAnimation::BeginCacheForCookedPlatformData()` never renders. It runs the same comparison, and an animation
whose content changed since its images were saved, or that has a dirty or a missing image, logs an error and cooks no
image. `FOdysseyAnimationCooker` then compresses each image to the block format of the platform
(`FOdysseyAnimationCookFormatResolver`, `FOdysseyAnimationCookedImages`).

Every image of an animation is compressed to one format: with alpha when an image has alpha, without otherwise.
`FOdysseyAnimationCooker::FindAlpha()` reads the saved alpha of each image, so choosing the format loads no pixels.
The pixels of an image are loaded only to compress it, when the derived data cache does not have its block.

A cook commandlet loads the saved file: the references initialized at load make every run of a saved animation
reuse its image.

## Animations saved with frame textures

An animation saved before the images and runs holds one texture per frame. `UOdysseyAnimation::PostLoad()` turns
each texture into a dirty image, and leaves a frame whose texture it cannot read without image, so a cook refuses
the animation until an editor save renders its images.

- At load, `UOdysseyAnimation::OnLegacyFramesLoaded()` reports the animation, and the OdysseyTiledImageMigration
  module (`FOdysseyLegacyAnimationLoadHandler`) lists its package in the notification of the converted packages
  (`FOdysseyLegacyMigrationNotifier`).
- At save, the OdysseyTiledImageMigration module adds the `OdysseyAnimationImages` asset registry tag to a package
  whose animations all pass `UOdysseyAnimation::AreAllImagesUpToDate()`. Its value is the revision of the renderer
  (`FOdysseyFrameRendererVersion`). A save that leaves an image dirty or missing adds no tag.
- The conversion of the Tools menu lists the packages holding an animation without the tag of this renderer,
  without loading them, and saves them. This covers the raster cells of the animation, which the load converts to
  tiled images. An animation whose images a later save left dirty, or that another renderer saved, is listed again.

## Playback off screen

A `UOdysseyAnimationPlayer` renders into a render target and does not know what shows it. The objects that show it
tell it whether they are on screen (`UOdysseyAnimationPlayer::SetViewerState()`, `FOdysseyAnimationViewers`):

- While viewers are recorded and none is on screen, the player keeps its time, its frame and its events, but renders
  no image. In a cooked game it reads no image block and sends none to the GPU.
- It renders the frame it is on as soon as a viewer is on screen. Removing its last viewer renders nothing at once,
  since a viewer often leaves because it is destroyed with its player: the next update of the player renders.
- A player with no recorded viewer always renders: a Blueprint, a widget or a tool may show its render target.
- An offline render, such as Movie Render Queue, always renders, and so does a render target that shows no image yet.

`UOdysseyAnimationComponent` is the viewer of its player as long as it is registered. In a game world it reports at
each tick, also while the game is paused, whether a view drew it on screen during the last half second or the last
three frames (`UPrimitiveComponent::GetLastRenderTimeOnScreen()`). A component that cannot tell reports that it is on
screen, so that it never lets another viewer suspend the player it shows: a component in an editor world, a component
whose tick is disabled, and a component whose **Off Screen Behaviour** property is Update. Update keeps the player
rendering, for a render target that something else also shows.

## Content the animation does not see change

A palette or a brush texture edited while the animation is not loaded changes what its vector cells render, and
the references initialized at load then trust images that are wrong. The **Refresh Animation Images** entry in the Asset Actions sub-menu of
the animation assets, and the `Odyssey.Animation.RefreshImages` console command, make every image dirty for the
next save to render it again (`UOdysseyAnimation::MarkImagesDirty()`).

A palette refreshed while the animation is loaded redraws the vector cells before it saves the animation.
